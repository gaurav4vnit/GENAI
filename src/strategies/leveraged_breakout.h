#pragma once

#include "../../src/strategy.h"
#include <stdexcept>

class LeveragedBreakoutStrategy : public Strategy {
public:
    LeveragedBreakoutStrategy(double trade_usd = 10.0, double leverage = 200.0, int lookback_minutes = 60, 
                              double sl_pct = 0.5, double tp_pct = 0.5);

    TradeSignal evaluate(const std::vector<double>& closes, int index) override;
    std::string name() const override;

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