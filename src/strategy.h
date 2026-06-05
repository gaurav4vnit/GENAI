#pragma once

#include <string>
#include <vector>

enum class TradeSignalType {
    Hold,
    Buy,
    Sell,
};

struct TradeSignal {
    TradeSignalType type = TradeSignalType::Hold;
    double quantity = 0;  // Changed to double to support fractional positions
};

class Strategy {
public:
    virtual ~Strategy() = default;
    virtual TradeSignal evaluate(const std::vector<double>& closes, int index) = 0;
    virtual std::string name() const = 0;
};

class SmaCrossoverStrategy : public Strategy {
public:
    SmaCrossoverStrategy(int short_window = 10, int long_window = 30, int base_quantity = 1)
        : short_window_(short_window), long_window_(long_window), base_quantity_(base_quantity) {
        if (short_window_ <= 0 || long_window_ <= short_window_) {
            throw std::invalid_argument("SMA windows must be positive and short_window < long_window");
        }
    }

    TradeSignal evaluate(const std::vector<double>& closes, int index) override {
        if (index < long_window_ || static_cast<int>(closes.size()) <= index) {
            return {TradeSignalType::Hold, 0};
        }

        double short_ma = average(closes, index - short_window_ + 1, index + 1);
        double long_ma = average(closes, index - long_window_ + 1, index + 1);

        if (short_ma > long_ma && position_ == 0) {
            position_ = 1;
            return {TradeSignalType::Buy, static_cast<double>(base_quantity_)};
        }
        if (short_ma < long_ma && position_ == 1) {
            position_ = 0;
            return {TradeSignalType::Sell, static_cast<double>(base_quantity_)};
        }
        return {TradeSignalType::Hold, 0};
    }

    std::string name() const override {
        return "SMA(" + std::to_string(short_window_) + "," + std::to_string(long_window_) + ")";
    }

private:
    int short_window_;
    int long_window_;
    int base_quantity_;
    int position_ = 0;

    double average(const std::vector<double>& values, int begin, int end) const {
        double sum = 0.0;
        for (int i = begin; i < end; ++i) {
            sum += values[i];
        }
        return sum / static_cast<double>(end - begin);
    }
};

class OneHourBreakoutStrategy : public Strategy {
public:
    OneHourBreakoutStrategy(int lookback_minutes = 60, double sl_pct = 0.5, double tp_pct = 0.5, int base_quantity = 1)
        : lookback_candles_(lookback_minutes), sl_pct_(sl_pct), tp_pct_(tp_pct), base_quantity_(base_quantity) {
        if (lookback_minutes <= 0) {
            throw std::invalid_argument("Lookback minutes must be positive");
        }
        if (sl_pct <= 0 || tp_pct <= 0) {
            throw std::invalid_argument("SL and TP percentages must be positive");
        }
    }

    TradeSignal evaluate(const std::vector<double>& closes, int index) override {
        if (static_cast<int>(closes.size()) <= index) {
            return {TradeSignalType::Hold, 0};
        }

        double current_price = closes[index];

        // Check if we have an open short position
        if (position_ == -1) {
            // Check take profit (price broke down past TP level)
            if (current_price <= tp_level_) {
                position_ = 0;
                tp_level_ = 0.0;
                sl_level_ = 0.0;
                entry_price_ = 0.0;
                return {TradeSignalType::Buy, static_cast<double>(base_quantity_)};
            }
            // Check stop loss (price broke up past SL level)
            if (current_price >= sl_level_) {
                position_ = 0;
                tp_level_ = 0.0;
                sl_level_ = 0.0;
                entry_price_ = 0.0;
                return {TradeSignalType::Buy, static_cast<double>(base_quantity_)};
            }
            return {TradeSignalType::Hold, 0};
        }

        // No open position, check for entry signal
        if (position_ == 0) {
            int window = std::min(lookback_candles_, index + 1);
            int start = index - window + 1;

            // Find the lowest and highest price in the available candle range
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

            // Entry signals:
            // 1. Price is near 1-hour low (within 0.5%) - short trade
            // 2. Price breaks below previous close while being in lower half of range
            double range = hour_high - hour_low;
            double lower_third = hour_low + range * 0.33;

            if (current_price < lower_third && index > 0) {
                // Price is in lower third of 1-hour range - good for short entry
                if (closes[index - 1] > current_price) {
                    // Confirm with downward momentum
                    entry_price_ = current_price;
                    sl_level_ = entry_price_ * (1.0 + sl_pct_ / 100.0);  // SL above for short
                    tp_level_ = entry_price_ * (1.0 - tp_pct_ / 100.0);  // TP below for short
                    position_ = -1;
                    return {TradeSignalType::Sell, static_cast<double>(base_quantity_)};
                }
            }
        }

        return {TradeSignalType::Hold, 0};
    }

    std::string name() const override {
        return "OneHourBreakout(SL=" + std::to_string(sl_pct_) + "%,TP=" + std::to_string(tp_pct_) + "%)";
    }

private:
    int lookback_candles_;      // Number of candles to look back (60 for 1 hour in 1m)
    double sl_pct_;             // Stop loss percentage
    double tp_pct_;             // Take profit percentage
    int base_quantity_;
    int position_ = 0;          // -1: short, 0: no position
    double entry_price_ = 0.0;
    double sl_level_ = 0.0;
    double tp_level_ = 0.0;
};

class LeveragedBreakoutStrategy : public Strategy {
public:
    LeveragedBreakoutStrategy(double trade_usd = 10.0, double leverage = 200.0, int lookback_minutes = 60, 
                              double sl_pct = 0.5, double tp_pct = 0.5)
        : trade_usd_(trade_usd), leverage_(leverage), lookback_candles_(lookback_minutes), 
          sl_pct_(sl_pct), tp_pct_(tp_pct) {
        if (trade_usd <= 0 || leverage <= 0) {
            throw std::invalid_argument("Trade USD and leverage must be positive");
        }
    }

    TradeSignal evaluate(const std::vector<double>& closes, int index) override {
        if (static_cast<int>(closes.size()) <= index) {
            return {TradeSignalType::Hold, 0};
        }

        double current_price = closes[index];

        // Check if we have an open short position
        if (position_ == -1) {
            // Check take profit (price broke down past TP level)
            if (current_price <= tp_level_) {
                position_ = 0;
                tp_level_ = 0.0;
                sl_level_ = 0.0;
                entry_price_ = 0.0;
                return {TradeSignalType::Buy, position_size_};
            }
            // Check stop loss (price broke up past SL level)
            if (current_price >= sl_level_) {
                position_ = 0;
                tp_level_ = 0.0;
                sl_level_ = 0.0;
                entry_price_ = 0.0;
                return {TradeSignalType::Buy, position_size_};
            }
            return {TradeSignalType::Hold, 0};
        }

        // No open position, check for entry signal
        if (position_ == 0) {
            int window = std::min(lookback_candles_, index + 1);
            int start = index - window + 1;

            // Find the lowest and highest price in the available candle range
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

            // Entry signals:
            // Price is in lower third of 1-hour range - good for short entry
            double range = hour_high - hour_low;
            double lower_third = hour_low + range * 0.33;

            if (current_price < lower_third && index > 0) {
                // Price is in lower third of 1-hour range
                if (closes[index - 1] > current_price) {
                    // Confirm with downward momentum
                    entry_price_ = current_price;
                    
                    // Calculate position size: (USD * leverage) / price
                    position_size_ = (trade_usd_ * leverage_) / current_price;
                    
                    sl_level_ = entry_price_ * (1.0 + sl_pct_ / 100.0);  // SL above for short
                    tp_level_ = entry_price_ * (1.0 - tp_pct_ / 100.0);  // TP below for short
                    position_ = -1;
                    return {TradeSignalType::Sell, position_size_};
                }
            }
        }

        return {TradeSignalType::Hold, 0};
    }

    std::string name() const override {
        return "LeveragedBreakout(" + std::to_string(trade_usd_) + "USD@" + std::to_string(leverage_) + "x)";
    }

private:
    double trade_usd_;          // Trade size in USD
    double leverage_;           // Leverage multiplier
    int lookback_candles_;      // Number of candles to look back (60 for 1 hour in 1m)
    double sl_pct_;             // Stop loss percentage
    double tp_pct_;             // Take profit percentage
    int position_ = 0;          // -1: short, 0: no position
    double position_size_ = 0.0;
    double entry_price_ = 0.0;
    double sl_level_ = 0.0;
    double tp_level_ = 0.0;
};

class LeveragedSMAStrategy : public Strategy {
public:
    LeveragedSMAStrategy(double trade_usd = 10.0, double leverage = 200.0, 
                         int short_window = 10, int long_window = 30)
        : trade_usd_(trade_usd), leverage_(leverage), short_window_(short_window), 
          long_window_(long_window) {
        if (trade_usd <= 0 || leverage <= 0) {
            throw std::invalid_argument("Trade USD and leverage must be positive");
        }
        if (short_window_ <= 0 || long_window_ <= short_window_) {
            throw std::invalid_argument("SMA windows must be positive and short_window < long_window");
        }
    }

    TradeSignal evaluate(const std::vector<double>& closes, int index) override {
        if (index < long_window_ || static_cast<int>(closes.size()) <= index) {
            return {TradeSignalType::Hold, 0};
        }

        double current_price = closes[index];
        double short_ma = average(closes, index - short_window_ + 1, index + 1);
        double long_ma = average(closes, index - long_window_ + 1, index + 1);

        if (short_ma > long_ma && position_ == 0) {
            // Calculate position size: (USD * leverage) / price
            position_size_ = (trade_usd_ * leverage_) / current_price;
            position_ = 1;
            return {TradeSignalType::Buy, position_size_};
        }
        if (short_ma < long_ma && position_ == 1) {
            position_ = 0;
            return {TradeSignalType::Sell, position_size_};
        }
        return {TradeSignalType::Hold, 0};
    }

    std::string name() const override {
        return "LeveragedSMA(" + std::to_string(trade_usd_) + "USD@" + std::to_string(leverage_) + "x)";
    }

private:
    double trade_usd_;
    double leverage_;
    int short_window_;
    int long_window_;
    int position_ = 0;
    double position_size_ = 0.0;

    double average(const std::vector<double>& values, int begin, int end) const {
        double sum = 0.0;
        for (int i = begin; i < end; ++i) {
            sum += values[i];
        }
        return sum / static_cast<double>(end - begin);
    }
};
