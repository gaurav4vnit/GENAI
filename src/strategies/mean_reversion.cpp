#include "../../src/strategy.h"
#include "mean_reversion.h"

MeanReversionStrategy::MeanReversionStrategy(double trade_usd, double leverage,
                                           int lookback, double threshold_pct,
                                           double sl_pct, double tp_pct)
    : trade_usd_(trade_usd), leverage_(leverage), lookback_(lookback),
      threshold_pct_(threshold_pct), sl_pct_(sl_pct), tp_pct_(tp_pct) {
}

TradeSignal MeanReversionStrategy::evaluate(const std::vector<double>& closes, int index) {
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

std::string MeanReversionStrategy::name() const {
    return "MeanReversion(" + std::to_string(lookback_) + "min@" + std::to_string(threshold_pct_) + "%@" + std::to_string(sl_pct_) + "%SL)";
}