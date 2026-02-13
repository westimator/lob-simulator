# Limit order book simulator

A C++ limit order book with price-time priority matching, capable of replaying [LOBSTER market data](https://data.lobsterdata.com/info/WhatIsLOBSTER.php).

![LOB Simulator TUI](assets/LOB-Simulator-TUI.gif)

## Overview

This project implements a single-instrument limit order book and matching engine in C++. It processes a stream of order messages (add, cancel, modify), replays them sequentially, and executes trades when incoming orders cross the spread. Orders are matched by best price first, then by arrival time within each price level. Supports partial fills and full order lifecycle management. Can also replay historical LOBSTER data and validate the resulting book state against known snapshots.

The data structures are modeled after what you'd see in a real trading system. 
- Bid and ask sides are stored as `std::map<Price, Level>` containers, descending for bids, ascending for asks, giving $O(\log P)$ access to the best price.
- Each price level holds a FIFO queue (`std::list<Order>`) to preserve time priority with $O(1)$ removal.
- There's also an `std::unordered_map<OrderId, OrderRef>` index that maps order IDs directly to their location (side, price, iterator), so cancels and modifies are $O(1)$ on average without needing to scan the book.

## Build

Requires CMake 3.14+ and a C++17 compiler.

```bash
mkdir build && cd build && cmake ../ && make && cd ../
```

This builds two executables:
- <ins>`lob_simulator`:</ins> A very simple CLI for replaying LOBSTER data
- <ins>`lob_simulator_tui`:</ins> TUI (terminal user interface) with real-time visualization

Run tests with:
```bash
# in build/ dir
ctest
```

Run benchmarks with:
```bash
./build/benchmark
```

## Performance

| Operation | Throughput |
|-----------|------------|
| Insert (no matching) | ~4.3M ops/sec |
| Cancel (random order) | ~2.1M ops/sec |
| Matching (aggressive) | ~8.0M ops/sec |
| Mixed workload (60% insert, 30% cancel, 10% modify) | ~4.4M ops/sec |

Benchmarked with 1M operations, compiled with `-O3` flag. Run `./build/benchmark` to reproduce.

## Usage

### `lob_simulator` (CLI)

```bash
# basic replay
./build/lob_simulator replay data/sample_lobster_messages.csv

# replay with validation against a book snapshot
./build/lob_simulator replay data/sample_lobster_messages.csv --validate data/sample_lobster_book.csv

# full AAPL dataset
./build/lob_simulator replay data/AAPL_2012-06-21_34200000_57600000_message_10.csv
```

### `lob_simulator_tui` (visual dashboard)

```bash
# launch TUI using speed multiplier (default: 10x)
./build/lob_simulator_tui replay data/AAPL_2012-06-21_34200000_57600000_message_10.csv --speed 1 
```

The dashboard displays:
- <ins>BBO panel:</ins> Best bid/offer prices with spread and midpoint
- <ins>Depth chart:</ins> ASCII visualization of order book depth (bids in green, asks in red)
- <ins>Trades panel:</ins> Scrolling list of recent executions
- <ins>Status bar:</ins> Replay progress, speed, and controls

Keyboard controls:

| Key | Action |
|-----|--------|
| `Space` | Pause/resume replay |
| `+` / `-` | Increase/decrease speed |
| `R` | Restart replay |
| `Q` | Quit |

The `data/` folder has sample LOBSTER files and a full AAPL dataset. See `data/README.md` for format info.

## Structure

- <ins>`include/`</ins>: Header files.
- <ins>`src/`</ins>: The actual implementation.
- <ins>`tests/`</ins>: Test files.
- <ins>`data/`</ins>: [LOBSTER sample data](https://data.lobsterdata.com/info/DataSamples.php).
