#pragma once

#include "../../src/strategy.h"

class MeanReversionStrategy : public Strategy {
public:
    MeanReversionStrategy(double trade_usd = 10.0, double leverage = 200.0,
                        int lookback = 5, double threshold_pct = 0.5,
                        double sl_pct = 0.25, double tp_pct = 0.25);

    TradeSignal evaluate(const std::vector<double>& closes, int index) override;
    std::string name() const override;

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