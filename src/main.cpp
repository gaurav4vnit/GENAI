#include "backtest.h"
#include "delta_exchange.h"
#include "strategy.h"
#include <chrono>
#include <ctime>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

// Funding times: 00:00, 08:00, 16:00 UTC (every 8 hours)
std::time_t getNextFundingTime(std::time_t now) {
    std::tm* utc_tm = std::gmtime(&now);
    int hour = utc_tm->tm_hour;
    int day = utc_tm->tm_mday;
    int month = utc_tm->tm_mon + 1;
    int year = utc_tm->tm_year + 1900;

    int next_funding_hour;
    if (hour < 8) {
        next_funding_hour = 8;
    } else if (hour < 16) {
        next_funding_hour = 16;
    } else {
        next_funding_hour = 0;  // Next day
    }

    utc_tm->tm_hour = next_funding_hour;
    utc_tm->tm_min = 0;
    utc_tm->tm_sec = 0;

    if (hour >= 16) {
        utc_tm->tm_mday = day + 1;
    }

    return std::mktime(utc_tm);
}

struct ProgramOptions {
    std::string mode = "backtest";
    std::string symbol = "BTCUSD";
    std::string api_key;
    std::string api_secret;
    std::string base_url = "https://api.india.delta.exchange";
    std::string history_file;
    std::string strategy = "breakout";
    bool use_leverage = false;
    double trade_usd = 10.0;
    double leverage = 200.0;
    int days = 200;
    int short_window = 10;
    int long_window = 30;
    int trade_size = 1;
    int interval_seconds = 60;
};

std::vector<double> generateSyntheticPrices(int days) {
    std::vector<double> prices;
    prices.reserve(days);
    double price = 30000.0;
    for (int i = 0; i < days; ++i) {
        double drift = (i % 2 == 0 ? 10.0 : -8.0);
        double noise = ((i % 7) - 3) * 0.5;
        price = std::max(1.0, price + drift + noise);
        prices.push_back(price);
    }
    return prices;
}

std::vector<double> loadPricesFromCsv(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Unable to read history file: " + path);
    }

    std::vector<double> closes;
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) {
            continue;
        }
        if (line.rfind("close", 0) == 0 || line.rfind("timestamp", 0) == 0) {
            continue;
        }
        std::istringstream parts(line);
        std::string value;
        if (std::getline(parts, value, ',')) {
            try {
                closes.push_back(std::stod(value));
            } catch (...) {
            }
        }
    }
    return closes;
}

void printBacktest(const BacktestMetrics& metrics) {
    std::cout << "Backtest results:\n";
    std::cout << "  Starting capital: $" << metrics.starting_cash << "\n";
    std::cout << "  Ending balance: $" << metrics.ending_cash << "\n";
    std::cout << "  Portfolio value: $" << metrics.ending_value << "\n";
    if (metrics.trades > 0) {
        std::cout << "\n  Fee Summary:\n";
        std::cout << "  Total fees paid: $" << metrics.fees_paid << "\n";
        std::cout << "  Average fee per trade: $" << (metrics.fees_paid / metrics.trades) << "\n";
        std::cout << "\n  Profit Summary:\n";
        std::cout << "  Gross profit (before fees): $" << metrics.gross_profit << " (" << metrics.return_pct << "%)\n";
        std::cout << "  Net profit (after fees): $" << metrics.net_profit << " (" << metrics.net_return_pct << "%)\n";
    } else {
        std::cout << "  Net profit/loss: $" << metrics.net_profit << "\n";
        std::cout << "  Return: " << metrics.net_return_pct << "%\n";
    }
    if (metrics.leverage_used > 1.0) {
        std::cout << "  Leverage: " << metrics.leverage_used << "x\n";
        std::cout << "  Max isolated margin reserved: $" << metrics.max_isolated_margin << "\n";
        std::cout << "  Max drawdown: " << metrics.max_drawdown << "%\n";
    }
    std::cout << "  Trades executed: " << metrics.trades << "\n";
}

void runBacktest(const ProgramOptions& options) {
    std::vector<double> closes;
    if (!options.history_file.empty()) {
        closes = loadPricesFromCsv(options.history_file);
        if (closes.empty()) {
            throw std::runtime_error("No close prices loaded from history file");
        }
    } else {
        closes = generateSyntheticPrices(options.days);
    }

    std::unique_ptr<Strategy> strategy;
    
    if (options.use_leverage) {
        if (options.strategy == "sma" || options.strategy == "lbs") {
            strategy = std::make_unique<LeveragedSMAStrategy>(options.trade_usd, options.leverage, 
                                                              options.short_window, options.long_window);
        } else if (options.strategy == "meanrev") {
            strategy = std::make_unique<MeanReversionStrategy>(options.trade_usd, options.leverage,
                                                               5, 0.5, 0.25, 0.25);
        } else if (options.strategy == "scalping") {
            strategy = std::make_unique<ScalpingStrategy>(options.trade_usd, options.leverage,
                                                          3, 8, 0.12, 0.05, 2);
        } else {
            strategy = std::make_unique<LeveragedBreakoutStrategy>(options.trade_usd, options.leverage);
        }
        Backtester engine(100.0, options.leverage, 0.05, true);  // verbose=true for trade logging
        BacktestMetrics metrics = engine.run(closes, *strategy);
        std::cout << "\nLeveraged Strategy Test (with 0.05% trading fees)\n";
        std::cout << "Strategy: " << strategy->name() << "\n";
        std::cout << "Symbol: " << options.symbol << "\n";
        printBacktest(metrics);
    } else {
        if (options.strategy == "sma") {
            strategy = std::make_unique<SmaCrossoverStrategy>(options.short_window, options.long_window, options.trade_size);
        } else {
            strategy = std::make_unique<OneHourBreakoutStrategy>(60, 0.5, 0.5, options.trade_size);
        }
        Backtester engine(100000.0, 1.0, 0.05);  // 100k USD with 0.05% fees
        BacktestMetrics metrics = engine.run(closes, *strategy);
        std::cout << "Strategy: " << strategy->name() << " (with 0.05% trading fees)\n";
        std::cout << "Symbol: " << options.symbol << "\n";
        printBacktest(metrics);
    }
}

void runLive(const ProgramOptions& options) {
    if (options.api_key.empty() || options.api_secret.empty()) {
        throw std::runtime_error("Live mode requires --api-key and --api-secret");
    }

    DeltaExchangeClient client(options.api_key, options.api_secret, options.base_url);
    std::cout << "Connecting to Delta Exchange at " << options.base_url << "...\n";

    std::unique_ptr<Strategy> strategy;
    if (options.strategy == "sma" && !options.use_leverage) {
        strategy = std::make_unique<SmaCrossoverStrategy>(options.short_window, options.long_window, options.trade_size);
    } else if (options.strategy == "lbs" || (options.strategy == "sma" && options.use_leverage)) {
        strategy = std::make_unique<LeveragedSMAStrategy>(options.trade_usd, options.leverage,
                                                         options.short_window, options.long_window);
    } else if (options.strategy == "meanrev") {
        strategy = std::make_unique<MeanReversionStrategy>(options.trade_usd, options.leverage,
                                                           5, 0.5, 0.25, 0.25);
    } else if (options.strategy == "scalping") {
        strategy = std::make_unique<ScalpingStrategy>(options.trade_usd, options.leverage,
                                                      0.65, 0.12, 0.05, 15, 1);
    } else {
        strategy = std::make_unique<LeveragedBreakoutStrategy>(options.trade_usd, options.leverage);
    }

    //std::chrono::seconds poll_interval(options.interval_seconds);
    while (true) {
        auto now = std::chrono::system_clock::now();
        auto end = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
        auto start = end - static_cast<std::int64_t>(3600);  // Last hour

        std::vector<double> closes = client.getHistoryCloses(options.symbol, "15m", start, end);
        if (closes.empty()) {
            std::cerr << "ERROR: Failed to fetch candle history for " << options.symbol << ".\n";
            std::cerr << "Check your API credentials, symbol name, and internet connection.\n";
        } else {
            if (closes.size() < 60) {
                std::cerr << "WARNING: Received " << closes.size() << " candles, using available data for strategy evaluation.\n";
                if (auto ticker = client.getTicker(options.symbol); ticker.has_value()) {
                    std::cout << "Latest price: " << *ticker << "\n";
                } else {
                    std::cerr << "Could not fetch ticker for validation.\n";
                }
            }

            TradeSignal signal = strategy->evaluate(closes, static_cast<int>(closes.size()) - 1);

            std::cout << "Live strategy: " << strategy->name() << "\n";
            std::cout << "Symbol: " << options.symbol << "\n";
            std::cout << "Last close: " << closes.back() << "\n";

            if (signal.type == TradeSignalType::Hold) {
                std::cout << "Signal: HOLD - no trade executed.\n";
            } else {
                std::string side = signal.type == TradeSignalType::Buy ? "buy" : "sell";
                std::cout << "Signal: " << side << " quantity=" << signal.quantity << "\n";
                std::cout << "Placing bracket order with SL=0.25% and TP=0.25% ...\n";
                DeltaBracketOrderResult bracket = client.placeBracketOrder(options.symbol, side, signal.quantity, 0.25, 0.25);
                if (!bracket.success) {
                    std::cerr << "Bracket order error: " << bracket.error_message << "\n";
                } else {
                    std::cout << "Bracket order submitted: entry_id=" << bracket.order_id
                              << " state=" << bracket.state
                              << " sl_id=" << bracket.stop_loss_order_id
                              << " tp_id=" << bracket.take_profit_order_id << "\n";
                }
            }

            if (auto position = client.getOpenPosition(options.symbol); position.has_value()) {
                std::cout << "Current position size=" << position->size << " entry_price=" << position->entry_price << "\n";
            } else {
                std::cout << "No open position returned by exchange.\n";
            }
        }

        //if (options.interval_seconds <= 0) {
            //break;
        //}

        //std::cout << "Waiting " << options.interval_seconds << " seconds before next evaluation...\n";
    }
}

ProgramOptions parseArgs(int argc, char* argv[]) {
    ProgramOptions options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--mode" && i + 1 < argc) {
            options.mode = argv[++i];
        } else if (arg == "--symbol" && i + 1 < argc) {
            options.symbol = argv[++i];
        } else if (arg == "--api-key" && i + 1 < argc) {
            options.api_key = argv[++i];
        } else if (arg == "--api-secret" && i + 1 < argc) {
            options.api_secret = argv[++i];
        } else if (arg == "--base-url" && i + 1 < argc) {
            options.base_url = argv[++i];
        } else if (arg == "--history-file" && i + 1 < argc) {
            options.history_file = argv[++i];
        } else if (arg == "--strategy" && i + 1 < argc) {
            options.strategy = argv[++i];
        } else if (arg == "--leverage" && i + 1 < argc) {
            options.use_leverage = true;
            options.leverage = std::stod(argv[++i]);
        } else if (arg == "--trade-usd" && i + 1 < argc) {
            options.trade_usd = std::stod(argv[++i]);
        } else if (arg == "--days" && i + 1 < argc) {
            options.days = std::stoi(argv[++i]);
        } else if (arg == "--short" && i + 1 < argc) {
            options.short_window = std::stoi(argv[++i]);
        } else if (arg == "--long" && i + 1 < argc) {
            options.long_window = std::stoi(argv[++i]);
        } else if (arg == "--quantity" && i + 1 < argc) {
            options.trade_size = std::stoi(argv[++i]);
        } else if (arg == "--interval" && i + 1 < argc) {
            options.interval_seconds = std::stoi(argv[++i]);
        } else if (arg == "--help") {
            std::cout << "Usage:\n";
            std::cout << "  --mode [backtest|live]           Select backtest or live trading mode\n";
            std::cout << "  --symbol SYMBOL                  Trading symbol, e.g. BTCUSD\n";
            std::cout << "  --strategy [sma|breakout|lbs|meanrev]        Choose strategy: SMA crossover, 1h breakout, leveraged SMA, or mean reversion\n";
            std::cout << "  --leverage N                     Enable leveraged trading (e.g. 200 for 200x)\n";
            std::cout << "  --trade-usd AMOUNT               Trade size in USD (default 10)\n";
            std::cout << "  --api-key KEY                    Delta Exchange API key (live only)\n";
            std::cout << "  --api-secret SECRET              Delta Exchange API secret (live only)\n";
            std::cout << "  --base-url URL                   Delta Exchange base URL\n";
            std::cout << "  --interval SECONDS               Poll interval for live mode (default 60)\n";
            std::cout << "  --history-file PATH              CSV file with close prices for backtest\n";
            std::cout << "  --days N                         Number of days to simulate for backtest\n";
            std::cout << "  --short N                        Short SMA window (for SMA strategy)\n";
            std::cout << "  --long N                         Long SMA window (for SMA strategy)\n";
            std::cout << "  --quantity N                     Trade quantity for live and backtest\n";
            std::exit(0);
        }
    }
    return options;
}

int main(int argc, char* argv[]) {
    try {
        ProgramOptions options = parseArgs(argc, argv);
        if (options.mode == "live") {
            runLive(options);
        } else {
            runBacktest(options);
        }
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
