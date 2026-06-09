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
    double quantity = 0;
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

    std::string name() const override {
        return "OneHourBreakout(SL=" + std::to_string(sl_pct_) + "%,TP=" + std::to_string(tp_pct_) + "%)";
    }

private:
    int lookback_candles_;
    double sl_pct_;
    double tp_pct_;
    int base_quantity_;
    int position_ = 0;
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

    std::string name() const override {
        return "LeveragedBreakout(" + std::to_string(trade_usd_) + "USD@" + std::to_string(leverage_) + "x)";
    }

private:
    double trade_usd_;
    double leverage_;
    int lookback_candles_;
    double sl_pct_;
    double tp_pct_;
    int position_ = 0;
    double position_size_ = 0.0;
    double entry_price_ = 0.0;
    double sl_level_ = 0.0;
    double tp_level_ = 0.0;
};

class MeanReversionStrategy : public Strategy {
public:
    MeanReversionStrategy(double trade_usd = 10.0, double leverage = 200.0,
                          int lookback = 5, double threshold_pct = 0.5,
                          double sl_pct = 0.25, double tp_pct = 0.25)
        : trade_usd_(trade_usd), leverage_(leverage), lookback_(lookback),
          threshold_pct_(threshold_pct), sl_pct_(sl_pct), tp_pct_(tp_pct) {
    }

    TradeSignal evaluate(const std::vector<double>& closes, int index) override {
        if (static_cast<int>(closes.size()) <= index || index < lookback_) {
            return {TradeSignalType::Hold, 0};
        }

        double current_price = closes[index];

        double sum = 0.0;
        for (int i = index - lookback_ + 1; i <= index; ++i) {
            sum += closes[i];
        }
        double avg = sum / lookback_;
        double deviation_pct = (current_price - avg) / avg * 100.0;

        if (position_ == 1) {
            double tp_price = entry_price_ * (1.0 + tp_pct_ / 100.0);
            double sl_price = entry_price_ * (1.0 - sl_pct_ / 100.0);
            if (current_price >= tp_price || current_price <= sl_price) {
                position_ = 0;
                return {TradeSignalType::Sell, position_size_};
            }
            return {TradeSignalType::Hold, 0};
        }
        if (position_ == -1) {
            double tp_price = entry_price_ * (1.0 - tp_pct_ / 100.0);
            double sl_price = entry_price_ * (1.0 + sl_pct_ / 100.0);
            if (current_price <= tp_price || current_price >= sl_price) {
                position_ = 0;
                return {TradeSignalType::Buy, position_size_};
            }
            return {TradeSignalType::Hold, 0};
        }

        if (deviation_pct <= -threshold_pct_) {
            entry_price_ = current_price;
            position_size_ = trade_usd_ / current_price;
            position_ = 1;
            return {TradeSignalType::Buy, position_size_};
        }
        if (deviation_pct >= threshold_pct_) {
            entry_price_ = current_price;
            position_size_ = trade_usd_ / current_price;
            position_ = -1;
            return {TradeSignalType::Sell, position_size_};
        }
        return {TradeSignalType::Hold, 0};
    }

    std::string name() const override {
        return "MeanReversion(" + std::to_string(lookback_) + "min@" + std::to_string(threshold_pct_) + "%@" + std::to_string(sl_pct_) + "%SL)";
    }

private:
    double trade_usd_;
    double leverage_;
    int lookback_;
    double threshold_pct_;
    double sl_pct_;
    double tp_pct_;
    int position_ = 0;
    double position_size_ = 0.0;
    double entry_price_ = 0.0;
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

class ScalpingStrategy : public Strategy {
public:
    ScalpingStrategy(double trade_usd = 10.0, double leverage = 200.0,
                     int ema_fast = 3, int ema_slow = 8,
                     double tp_pct = 0.12, double sl_pct = 0.05,
                     int cooldown_candles = 2)
        : trade_usd_(trade_usd), leverage_(leverage),
          ema_fast_(ema_fast), ema_slow_(ema_slow),
          tp_pct_(tp_pct), sl_pct_(sl_pct),
          cooldown_candles_(cooldown_candles) {
    }

    TradeSignal evaluate(const std::vector<double>& closes, int index) override {
        if (static_cast<int>(closes.size()) <= ema_slow_ || index < ema_slow_) {
            return {TradeSignalType::Hold, 0};
        }

        if (position_ != 0) {
            if (index - entry_index_ >= cooldown_candles_) {
                position_ = 0;
                return {TradeSignalType::Hold, 0};
            }

            double current_price = closes[index];
            double tp_price = entry_price_ * (1.0 + tp_pct_ / 100.0);
            double sl_price = entry_price_ * (1.0 - sl_pct_ / 100.0);

            if (position_ == 1) {
                if (current_price >= tp_price || current_price <= sl_price) {
                    position_ = 0;
                    return {TradeSignalType::Sell, position_size_};
                }
            } else if (position_ == -1) {
                double tp_price_short = entry_price_ * (1.0 - tp_pct_ / 100.0);
                double sl_price_short = entry_price_ * (1.0 + sl_pct_ / 100.0);
                if (current_price <= tp_price_short || current_price >= sl_price_short) {
                    position_ = 0;
                    return {TradeSignalType::Buy, position_size_};
                }
            }
            return {TradeSignalType::Hold, 0};
        }

        double fast_ema = computeEMA(closes, index, ema_fast_);
        double slow_ema = computeEMA(closes, index, ema_slow_);
        double prev_fast_ema = computeEMA(closes, index - 1, ema_fast_);
        double prev_slow_ema = computeEMA(closes, index - 1, ema_slow_);

        double current_price = closes[index];

        if (fast_ema > slow_ema && prev_fast_ema <= prev_slow_ema && position_ == 0) {
            entry_price_ = current_price;
            position_size_ = trade_usd_ / current_price;
            position_ = 1;
            entry_index_ = index;
            return {TradeSignalType::Buy, position_size_};
        }

        if (fast_ema < slow_ema && prev_fast_ema >= prev_slow_ema && position_ == 0) {
            entry_price_ = current_price;
            position_size_ = trade_usd_ / current_price;
            position_ = -1;
            entry_index_ = index;
            return {TradeSignalType::Sell, position_size_};
        }

        return {TradeSignalType::Hold, 0};
    }

    std::string name() const override {
        return "Scalping(EMA" + std::to_string(ema_fast_) + "/" + std::to_string(ema_slow_) + ",TP=" + std::to_string(tp_pct_) + "%,SL=" + std::to_string(sl_pct_) + "%)";
    }

private:
    double trade_usd_;
    double leverage_;
    int ema_fast_;
    int ema_slow_;
    double tp_pct_;
    double sl_pct_;
    int cooldown_candles_;

    int position_ = 0;
    double position_size_ = 0.0;
    double entry_price_ = 0.0;
    int entry_index_ = 0;

    double computeEMA(const std::vector<double>& closes, int index, int period) const {
        if (index < period - 1) {
            return 0.0;
        }
        double multiplier = 2.0 / (period + 1);
        double sum = 0.0;
        for (int i = 0; i < period; ++i) {
            sum += closes[i];
        }
        double ema = sum / period;
        for (int i = period; i <= index; ++i) {
            ema = (closes[i] - ema) * multiplier + ema;
        }
        return ema;
    }
};
