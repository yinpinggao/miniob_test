/* Copyright (c) 2021 OceanBase and/or its affiliates. All rights reserved.
miniob is licensed under Mulan PSL v2.
You can use this software according to the terms and conditions of the Mulan PSL v2.
You may obtain a copy of Mulan PSL v2 at:
         http://license.coscl.org.cn/MulanPSL2
THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
See the Mulan PSL v2 for more details. */

#include "common/type/date_type.h"

#include <iomanip>
#include <limits>
#include <sstream>

#include "common/lang/comparator.h"
#include "common/lang/string.h"
#include "common/log/log.h"
#include "common/value.h"
#include "storage/common/column.h"

using namespace std;

namespace {

inline bool is_leap_year(int64_t year) { return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0); }

}  // namespace

////////////////////////////////////////////////////////////////////////////////

DateType::DateType() : DataType(AttrType::DATES) {}

int DateType::compare(const Value &left, const Value &right) const
{
  ASSERT(left.attr_type() == AttrType::DATES, "left type is not date");

  const Value *right_value = &right;
  Value        converted;
  if (right.attr_type() != AttrType::DATES) {
    RC rc = Value::cast_to(right, AttrType::DATES, converted);
    if (rc != RC::SUCCESS) {
      LOG_WARN("failed to cast right value to date. rc=%s", strrc(rc));
      return INT32_MAX;
    }
    right_value = &converted;
  }

  const int32_t lhs = left.get_date();
  const int32_t rhs = right_value->get_date();
  return common::compare_int((void *)&lhs, (void *)&rhs);
}

int DateType::compare(const Column &left, const Column &right, int left_idx, int right_idx) const
{
  ASSERT(left.attr_type() == AttrType::DATES, "left column type is not date");
  ASSERT(right.attr_type() == AttrType::DATES, "right column type is not date");

  const int32_t *left_data  = reinterpret_cast<const int32_t *>(left.data());
  const int32_t *right_data = reinterpret_cast<const int32_t *>(right.data());
  return common::compare_int((void *)&left_data[left_idx], (void *)&right_data[right_idx]);
}

RC DateType::cast_to(const Value &val, AttrType type, Value &result) const
{
  ASSERT(val.attr_type() == AttrType::DATES, "value type is not date");

  switch (type) {
    case AttrType::DATES: {
      result.set_date(val.get_date());
      return RC::SUCCESS;
    }
    case AttrType::INTS: {
      result.set_int(val.get_date());
      return RC::SUCCESS;
    }
    case AttrType::FLOATS: {
      result.set_float(static_cast<float>(val.get_date()));
      return RC::SUCCESS;
    }
    case AttrType::CHARS: {
      string text = format(val.get_date());
      result.set_string(text.c_str());
      return RC::SUCCESS;
    }
    default: {
      LOG_WARN("unsupported cast from DATE to %s", attr_type_to_string(type));
      return RC::SCHEMA_FIELD_TYPE_MISMATCH;
    }
  }
}

int DateType::cast_cost(AttrType type)
{
  if (type == AttrType::DATES) {
    return 0;
  }
  if (type == AttrType::INTS || type == AttrType::FLOATS || type == AttrType::CHARS) {
    return 1;
  }
  return INT32_MAX;
}

RC DateType::to_string(const Value &val, string &result) const
{
  ASSERT(val.attr_type() == AttrType::DATES, "value type is not date");
  result = format(val.get_date());
  return RC::SUCCESS;
}

RC DateType::set_value_from_str(Value &val, const string &data) const
{
  string text = data;
  common::strip(text);
  if (text.size() >= 2 &&
      ((text.front() == '\'' && text.back() == '\'') || (text.front() == '"' && text.back() == '"'))) {
    text = text.substr(1, text.size() - 2);
  }

  int32_t days = 0;
  RC      rc   = parse(text, days);
  if (rc != RC::SUCCESS) {
    return rc;
  }

  val.set_date(days);
  return RC::SUCCESS;
}

bool DateType::is_valid_date(int year, int month, int day)
{
  if (month < 1 || month > 12) {
    return false;
  }

  if (day < 1 || day > 31) {
    return false;
  }

  static const int kDaysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int              max_day        = kDaysInMonth[month - 1];
  if (month == 2 && is_leap_year(year)) {
    max_day = 29;
  }
  return day <= max_day;
}

RC DateType::parse(const string &text, int32_t &days)
{
  if (text.empty()) {
    return RC::SCHEMA_FIELD_TYPE_MISMATCH;
  }

  int  year  = 0;
  int  month = 0;
  int  day   = 0;
  char dash1 = 0;
  char dash2 = 0;

  istringstream ss(text);
  ss >> year >> dash1 >> month >> dash2 >> day;
  if (!ss || dash1 != '-' || dash2 != '-' || !ss.eof()) {
    LOG_WARN("invalid date literal format: %s", text.c_str());
    return RC::SCHEMA_FIELD_TYPE_MISMATCH;
  }

  if (!is_valid_date(year, month, day)) {
    LOG_WARN("invalid calendar date: %s", text.c_str());
    return RC::SCHEMA_FIELD_TYPE_MISMATCH;
  }

  const int64_t days64 = days_from_civil(year, month, day);
  if (days64 < std::numeric_limits<int32_t>::min() || days64 > std::numeric_limits<int32_t>::max()) {
    LOG_WARN("date out of supported range: %s", text.c_str());
    return RC::SCHEMA_FIELD_TYPE_MISMATCH;
  }

  days = static_cast<int32_t>(days64);
  return RC::SUCCESS;
}

string DateType::format(int32_t days)
{
  int32_t year  = 0;
  int32_t month = 0;
  int32_t day   = 0;
  civil_from_days(days, year, month, day);

  ostringstream oss;
  oss << year << '-' << setw(2) << setfill('0') << month << '-' << setw(2) << setfill('0') << day;
  return oss.str();
}

int64_t DateType::days_from_civil(int64_t year, int64_t month, int64_t day)
{
  year -= month <= 2;
  const int64_t era = (year >= 0 ? year : year - 399) / 400;
  const auto    yoe = static_cast<uint64_t>(year - era * 400);                   // [0, 399]
  const auto    doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;  // [0, 365]
  const auto    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;                     // [0, 146096]
  return era * 146097 + static_cast<int64_t>(doe) - 719468;                      // 1970-01-01 -> 0
}

void DateType::civil_from_days(int64_t z, int32_t &year, int32_t &month, int32_t &day)
{
  z += 719468;
  const int64_t  era = (z >= 0 ? z : z - 146096) / 146097;
  const uint32_t doe = static_cast<uint32_t>(z - era * 146097);                // [0, 146096]
  const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;  // [0, 399]
  int64_t        y   = static_cast<int64_t>(yoe) + era * 400;
  const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);  // [0, 365]
  const uint32_t mp  = (5 * doy + 2) / 153;                      // [0, 11]
  const uint32_t d   = doy - (153 * mp + 2) / 5 + 1;             // [1, 31]
  const uint32_t m   = mp + (mp < 10 ? 3 : -9);                  // [1, 12]
  y += (m <= 2);

  year  = static_cast<int32_t>(y);
  month = static_cast<int32_t>(m);
  day   = static_cast<int32_t>(d);
}
