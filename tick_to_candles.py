#!/usr/bin/env python3
"""
Convert tick data to 1-minute OHLC candles.
Input: CSV with columns: symbol, price, quantity, timestamp, side
Output: close_prices.csv with one close price per line
"""

import pandas as pd
import sys
from datetime import datetime

def convert_ticks_to_candles(input_file, output_file, timeframe='1min'):
    """
    Convert tick data to OHLC candles
    
    Args:
        input_file: Path to tick data CSV
        output_file: Path to output close prices file
        timeframe: Candle timeframe (default '1min')
    """
    try:
        # Read the tick data
        print(f"Reading tick data from {input_file}...")
        df = pd.read_csv(input_file)
        
        # Check columns
        print(f"Columns found: {list(df.columns)}")
        
        # Expected columns: symbol, price, quantity, timestamp, side
        if len(df.columns) < 4:
            raise ValueError(f"Expected at least 4 columns, found {len(df.columns)}")
        
        # Get column names (may vary)
        cols = [col.strip() for col in df.columns]
        
        # Find price and timestamp columns
        price_col = None
        timestamp_col = None
        
        for col in cols:
            col_lower = col.lower()
            if 'price' in col_lower:
                price_col = col
            if 'timestamp' in col_lower or 'time' in col_lower:
                timestamp_col = col
        
        # Fallback to positional if names don't match
        if price_col is None:
            price_col = cols[1]  # Usually 2nd column
        if timestamp_col is None:
            timestamp_col = cols[3]  # Usually 4th column
        
        print(f"Using price column: {price_col}")
        print(f"Using timestamp column: {timestamp_col}")
        
        # Convert timestamp to datetime
        df['timestamp_dt'] = pd.to_datetime(df[timestamp_col], format='mixed')
        
        # Set timestamp as index
        df.set_index('timestamp_dt', inplace=True)
        
        # Resample to OHLC candles
        print(f"Aggregating ticks into {timeframe} candles...")
        candles = df[price_col].resample(timeframe).agg({
            'open': 'first',
            'high': 'max',
            'low': 'min',
            'close': 'last'
        })
        
        # Remove NaN candles
        candles = candles.dropna()
        
        print(f"Generated {len(candles)} candles")
        
        # Save close prices only
        close_prices = candles['close'].values
        
        print(f"Writing {len(close_prices)} close prices to {output_file}...")
        with open(output_file, 'w') as f:
            for price in close_prices:
                f.write(f"{price:.8g}\n")
        
        print(f"✓ Conversion complete!")
        print(f"  Min price: {close_prices.min():.2f}")
        print(f"  Max price: {close_prices.max():.2f}")
        print(f"  First candle close: {close_prices[0]:.2f}")
        print(f"  Last candle close: {close_prices[-1]:.2f}")
        
    except Exception as e:
        print(f"✗ Error: {e}", file=sys.stderr)
        sys.exit(1)

if __name__ == '__main__':
    if len(sys.argv) < 2:
        print("Usage: python3 tick_to_candles.py <input_csv> [output_csv] [timeframe]")
        print("Example: python3 tick_to_candles.py BTCUSD_2026-05.csv close_prices.csv 1min")
        sys.exit(1)
    
    input_file = sys.argv[1]
    output_file = sys.argv[2] if len(sys.argv) > 2 else 'close_prices.csv'
    timeframe = sys.argv[3] if len(sys.argv) > 3 else '1min'
    
    convert_ticks_to_candles(input_file, output_file, timeframe)
