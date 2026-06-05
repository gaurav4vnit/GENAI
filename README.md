# GENAI – C++ Delta Exchange Algo Trading Bot

A high-performance C++20 trading bot for the Delta Exchange with backtesting and live trading capabilities.

## Build

```bash
cmake -S . -B build
cmake --build build
```

Requires: libcurl, OpenSSL (macOS: `brew install curl openssl`)

## Usage

### Backtest Mode (default)

Run a backtest with synthetic price data:
```bash
./build/GENAI --mode backtest
```

With custom parameters:
```bash
./build/GENAI --mode backtest --symbol BTCUSD --days 200 --short 10 --long 30 --quantity 1
```

Load prices from a CSV file:
```bash
./build/GENAI --mode backtest --history-file prices.csv
```

**CSV Format:** One close price per line (no header), e.g.:
```
30000.5
30050.2
29950.1
...
```

> Leveraged backtests now simulate isolated margin: each position reserves its own collateral and funding costs are applied against that isolated margin first.

### Live Trading Mode

Execute live SMA crossover trades on Delta Exchange:
```bash
./build/GENAI --mode live --api-key YOUR_API_KEY --api-secret YOUR_API_SECRET --symbol BTCUSD
```

Optional parameters:
```bash
./build/GENAI --mode live \
  --api-key KEY \
  --api-secret SECRET \
  --symbol BTCUSD \
  --short 10 \
  --long 30 \
  --quantity 1 \
  --base-url https://api.india.delta.exchange
```

## Architecture

- `src/http_client.h/cpp` – Low-level HTTP requests (libcurl)
- `src/json_utils.h` – Lightweight JSON parser
- `src/delta_exchange.h/cpp` – Delta Exchange REST API client with HMAC-SHA256 signing
- `src/strategy.h` – Strategy interface and SMA crossover implementation
- `src/backtest.h` – Backtester engine
- `src/main.cpp` – CLI entrypoint and mode dispatcher

## Example Output

### Backtest

```
Strategy: SMA(10,30)
Symbol: BTCUSD
Backtest results:
  Starting cash: 100000
  Ending cash: 102500
  Ending value: 135200
  Net profit: 35200
  Return: 35.2%
  Trades: 8
```

### Live

```
Live strategy: SMA(10,30)
Symbol: BTCUSD
Last close: 35000.5
Signal: buy quantity=1
Order submitted: id=12345 state=open_pending
Current position size=1 entry_price=35000.5
```

## Help

```bash
./build/GENAI --help
```
