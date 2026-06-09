#include "../../src/strategy.h"
#include "leveraged_breakout.h"

LeveragedBreakoutStrategy::LeveragedBreakoutStrategy(double trade_usd, double leverage, int lookback_minutes, 
                                                   double sl_pct, double tp_pct)
    : trade_usd_(trade_usd), leverage_(leverage), lookback_candles_(lookback_minutes), 
      sl_pct_(sl_pct), tp_pct_(tp_pct) {
    if (trade_usd <= 0 || leverage <= 0) {
        throw std::invalid_argument("Trade USD and leverage must be positive");
    }
}

TradeSignal LeveragedBreakoutStrategy::evaluate(const std::vector<double>& closes, int index) {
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
            return {TradeSignalType::Buy, position_size_};
        }
        if (current_price >= sl_level_) {
            position_ = 0;
            tp_level_ = 0.0;
            sl_level_ = 0.0;
            entry_price_ = 0.0;
            return {TradeSignalType::Buy, position_size_};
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
                position_size_ = (trade_usd_ * leverage_) / current_price;
                sl_level_ = entry_price_ * (1.0 + sl_pct_ / 100.0);
                tp_level_ = entry_price_ * (1.0 - tp_pct_ / 100.0);
                position_ = -1;
                return {TradeSignalType::Sell, position_size_};
            }
        }
    }

    return {TradeSignalType::Hold, 0};
}

std::string LeveragedBreakoutStrategy::name() const {
    return "LeveragedBreakout(" + std::to_string(trade_usd_) + "USD@" + std::to_string(leverage_) + "x)";
}