#include "../../src/strategy.h"
#include "one_hour_breakout.h"

OneHourBreakoutStrategy::OneHourBreakoutStrategy(int lookback_minutes, double sl_pct, double tp_pct, int base_quantity)
    : lookback_candles_(lookback_minutes), sl_pct_(sl_pct), tp_pct_(tp_pct), base_quantity_(base_quantity) {
    if (lookback_minutes <= 0) {
        throw std::invalid_argument("Lookback minutes must be positive");
    }
    if (sl_pct <= 0 || tp_pct <= 0) {
        throw std::invalid_argument("SL and TP percentages must be positive");
    }
}

TradeSignal OneHourBreakoutStrategy::evaluate(const std::vector<double>& closes, int index) {
    if (static_cast<int>(closes.size()) <= index) {
        return {TradeSignalType::Hold, 0};
    }

    double current_price = closes[index];

    if (position_ == -1) {
        if (current_price <= tp_level_) {
            position_ = 0;
            tp_level_ = 0.0;
            sl_level_ = 0.0;
            entry_price_ = 0.0;
            return {TradeSignalType::Buy, static_cast<double>(base_quantity_)};
        }
        if (current_price >= sl_level_) {
            position_ = 0;
            tp_level_ = 0.0;
            sl_level_ = 0.0;
            entry_price_ = 0.0;
            return {TradeSignalType::Buy, static_cast<double>(base_quantity_)};
        }
        return {TradeSignalType::Hold, 0};
    }

    if (position_ == 0) {
        int window = std::min(lookback_candles_, index + 1);
        int start = index - window + 1;

        double hour_low = closes[start];
        double hour_high = closes[start];
        
        for (int i = start + 1; i <= index; ++i) {
            if (closes[i] < hour_low) {
                hour_low = closes[i];
            }
            if (closes[i] > hour_high) {
                hour_high = closes[i];
            }
        }

        double range = hour_high - hour_low;
        double lower_third = hour_low + range * 0.33;

        if (current_price < lower_third && index > 0) {
            if (closes[index - 1] > current_price) {
                entry_price_ = current_price;
                sl_level_ = entry_price_ * (1.0 + sl_pct_ / 100.0);
                tp_level_ = entry_price_ * (1.0 - tp_pct_ / 100.0);
                position_ = -1;
                return {TradeSignalType::Sell, static_cast<double>(base_quantity_)};
            }
        }
    }

    return {TradeSignalType::Hold, 0};
}

std::string OneHourBreakoutStrategy::name() const {
    return "OneHourBreakout(SL=" + std::to_string(sl_pct_) + "%,TP=" + std::to_string(tp_pct_) + "%)";
}