#pragma once
#include "common/type/data_type.h"
class DateType final : public DataType
{
public:
  DateType();
  int           compare(const Value &left, const Value &right) const override;
  int           compare(const Column &left, const Column &right, int left_idx, int right_idx) const override;
  RC            cast_to(const Value &val, AttrType type, Value &result) const override;
  int           cast_cost(AttrType type) override;
  RC            to_string(const Value &val, string &result) const override;
  RC            set_value_from_str(Value &val, const string &data) const override;
  static bool   is_valid_date(int year, int month, int day);
  static RC     parse(const string &text, int32_t &days);
  static string format(int32_t days);

private:
  static int64_t days_from_civil(int64_t year, int64_t month, int64_t day);
  static void    civil_from_days(int64_t days, int32_t &year, int32_t &month, int32_t &day);
};
