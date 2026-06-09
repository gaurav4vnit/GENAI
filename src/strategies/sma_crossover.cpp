#include "../../src/strategy.h"
#include "sma_crossover.h"

SmaCrossoverStrategy::SmaCrossoverStrategy(int short_window, int long_window, int base_quantity)
    : short_window_(short_window), long_window_(long_window), base_quantity_(base_quantity) {
    if (short_window_ <= 0 || long_window_ <= short_window_) {
        throw std::invalid_argument("SMA windows must be positive and short_window < long_window");
    }
}

TradeSignal SmaCrossoverStrategy::evaluate(const std::vector<double>& closes, int index) {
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

std::string SmaCrossoverStrategy::name() const {
    return "SMA(" + std::to_string(short_window_) + "," + std::to_string(long_window_) + ")";
}

double SmaCrossoverStrategy::average(const std::vector<double>& values, int begin, int end) const {
    double sum = 0.0;
    for (int i = begin; i < end; ++i) {
        sum += values[i];
    }
    return sum / static_cast<double>(end - begin);
}