#pragma once

#include "strategy.h"
#include <algorithm>
#include <vector>
#include <cstdio>

struct BacktestMetrics {
    double starting_cash = 0.0;
    double ending_cash = 0.0;
    double ending_value = 0.0;
    double gross_profit = 0.0;
    double fees_paid = 0.0;
    double net_profit = 0.0;
    double return_pct = 0.0;
    double net_return_pct = 0.0;
    int trades = 0;
    double max_drawdown = 0.0;
    double leverage_used = 1.0;
    double max_isolated_margin = 0.0;
};

class Backtester {
public:
    explicit Backtester(double starting_cash = 100000.0, double leverage = 1.0, double fee_pct = 0.05, bool verbose = false)
        : starting_cash_(starting_cash), leverage_(leverage), fee_pct_(fee_pct), verbose_(verbose) {}

    BacktestMetrics run(const std::vector<double>& closes, Strategy& strategy) {
        if (closes.empty()) {
            throw std::invalid_argument("No price history provided for backtest");
        }

        double cash = starting_cash_;
        double position = 0.0;
        double entry_price = 0.0;
        double locked_margin = 0.0;          // isolated margin reserved for the current position
        double max_equity = starting_cash_;
        double max_locked_margin = 0.0;
        int trades = 0;
        double total_fees = 0.0;
        double total_funding = 0.0;
        int position_start_index = -1;
        const double SLIPPAGE_PCT = 0.1;        // 0.1% slippage on entry/exit
        const double FUNDING_RATE_PER_HOUR = 0.01;  // 0.01% per hour

        for (int index = 0; index < static_cast<int>(closes.size()); ++index) {
            double price = closes[index];
            
            // Apply funding rate if holding position (every hour = 60 candles of 1-min)
            if (position > 0.0 && position_start_index >= 0) {
                if ((index - position_start_index) % 60 == 0 && index > position_start_index) {
                    double notional = position * price;
                    double funding = notional * (FUNDING_RATE_PER_HOUR / 100.0);
                    if (locked_margin >= funding) {
                        locked_margin -= funding;
                    } else {
                        double shortfall = funding - locked_margin;
                        locked_margin = 0.0;
                        cash -= shortfall;
                    }
                    total_funding += funding;
                }
            }
            
            // Check liquidation: position underwater beyond isolated margin
            if (position > 0.0) {
                double position_value = position * price;
                double entry_notional = position * entry_price;
                double unrealized_loss = entry_notional - position_value;

                if (unrealized_loss > locked_margin * 0.95) {
                    // Close the position at a haircut and wipe the isolated margin
                    cash += position_value * 0.95;
                    locked_margin = 0.0;
                    position = 0.0;
                    entry_price = 0.0;
                    position_start_index = -1;
                    trades += 1;
                }
            }

            auto signal = strategy.evaluate(closes, index);

            if (signal.type == TradeSignalType::Buy && position == 0.0 && signal.quantity > 0) {
                double size = signal.quantity;
                // Apply slippage: worst execution price (pay more on entry)
                double slippage_price = price * (1.0 + SLIPPAGE_PCT / 100.0);
                double notional = slippage_price * size;
                double fee = notional * (fee_pct_ / 100.0);
                double margin_required = notional / leverage_;
                double total_required = margin_required + fee;
                
                if (cash >= total_required) {
                    entry_price = slippage_price;
                    position = size;
                    locked_margin = margin_required;
                    cash -= total_required;
                    total_fees += fee;
                    position_start_index = index;
                    trades += 1;
                    max_locked_margin = std::max(max_locked_margin, locked_margin);
                    if (verbose_) {
                        std::printf("BUY #%d @ candle %d: price=$%.2f, size=%.6f, notional=$%.2f, margin=$%.2f, cash=$%.2f\n",
                                   trades, index, slippage_price, size, notional, margin_required, cash);
                    }
                }
            } else if (signal.type == TradeSignalType::Sell && position > 0.0) {
                // Apply slippage: worst execution price (get less on exit)
                double slippage_price = price * (1.0 - SLIPPAGE_PCT / 100.0);
                double notional = slippage_price * position;
                double fee = notional * (fee_pct_ / 100.0);
                double pnl = notional - (position * entry_price);
                cash += locked_margin + pnl - fee;
                total_fees += fee;
                locked_margin = 0.0;
                if (verbose_) {
                    std::printf("SELL #%d @ candle %d: price=$%.2f, entry=$%.2f, pnl=$%.2f, cash=$%.2f\n",
                               trades + 1, index, slippage_price, entry_price, pnl, cash);
                }
                position = 0.0;
                entry_price = 0.0;
                position_start_index = -1;
                trades += 1;
            }

            double unrealized_pnl = position > 0.0 ? (position * price) - (position * entry_price) : 0.0;
            double current_equity = cash + locked_margin + unrealized_pnl;
            if (current_equity > max_equity) {
                max_equity = current_equity;
            }
        }

        double final_unrealized_pnl = position > 0.0 ? (position * closes.back()) - (position * entry_price) : 0.0;
        double ending_value = cash + locked_margin + final_unrealized_pnl;
        double drawdown = max_equity > 0 ? (max_equity - ending_value) / max_equity : 0;
        double gross_profit = ending_value - starting_cash_ + total_fees + total_funding;
        double net_profit = ending_value - starting_cash_;

        BacktestMetrics result;
        result.starting_cash = starting_cash_;
        result.ending_cash = cash;
        result.ending_value = ending_value;
        result.gross_profit = gross_profit;
        result.fees_paid = total_fees + total_funding;
        result.net_profit = net_profit;
        result.return_pct = starting_cash_ > 0 ? (gross_profit / starting_cash_ - 1.0) * 100.0 : 0;
        result.net_return_pct = starting_cash_ > 0 ? (net_profit / starting_cash_ - 1.0) * 100.0 : 0;
        result.trades = trades;
        result.max_drawdown = drawdown * 100.0;
        result.leverage_used = leverage_;
        result.max_isolated_margin = max_locked_margin;
        return result;
    }

private:
    double starting_cash_;
    double leverage_;
    double fee_pct_;  // Fee percentage per trade (e.g., 0.05 for 0.05%)
    bool verbose_;    // Enable trade logging
};
