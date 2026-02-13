# LOBSTER Data Format

This directory contains sample data in LOBSTER (Limit Order Book System - The Efficient Reconstructor) format for testing and validation.

## Data Files

### Sample Files (for testing)

- `sample_lobster_messages.csv` - 15 sample order book events
- `sample_lobster_book.csv` - corresponding book snapshots (one per message)

### Full AAPL Sample (from LOBSTER)

- `AAPL_2012-06-21_34200000_57600000_message_10.csv` - AAPL message data
- `AAPL_2012-06-21_34200000_57600000_orderbook_10.csv` - AAPL orderbook snapshots

Source: https://data.lobsterdata.com/info/DataSamples.php

```bash
curl -O https://data.lobsterdata.com/info/sample/LOBSTER_SampleFile_AAPL_2012-06-21_10.zip
```

## Message File Format

Each row in a message file represents one order book event:

```
timestamp,event_type,order_id,size,price,direction
```

### Columns

| Column | Description |
|--------|-------------|
| timestamp | Seconds since midnight (with decimal precision) |
| event_type | Type of event (see below) |
| order_id | Unique identifier for the order |
| size | Number of shares |
| price | Price in integer format (dollar * 10000) |
| direction | 1 = buy (bid), -1 = sell (ask) |

### Event Types

| Code | Type | Description |
|------|------|-------------|
| 1 | Submission | New limit order added to book |
| 2 | Partial Cancellation | Reduce order quantity |
| 3 | Deletion | Full order cancellation |
| 4 | Visible Execution | Trade against visible order |
| 5 | Hidden Execution | Trade against hidden order |
| 7 | Trading Halt | Trading halt indicator |

### Example

```csv
34200.000100000,1,1001,100,999900,1
```

This represents:
- Timestamp: 34200.0001 seconds since midnight (09:30:00.0001)
- Event: Submission (new order)
- Order ID: 1001
- Size: 100 shares
- Price: 999900 = $99.99
- Direction: Buy (bid)

## Orderbook File Format

Each row in an orderbook file represents a snapshot of the book state after the corresponding message:

```
ask_price_1,ask_size_1,bid_price_1,bid_size_1,ask_price_2,ask_size_2,bid_price_2,bid_size_2,...
```

The file contains 4 columns per price level (alternating ask/bid):
1. Ask price at level N
2. Ask size at level N
3. Bid price at level N
4. Bid size at level N

### Special Values

- Empty ask levels use price `9999999999` and size `0`
- Empty bid levels use price `-9999999999` and size `0`

### Example (5 levels)

```csv
1000100,20,999900,125,1000200,120,999800,200,1000250,50,999700,200,1000300,90,-9999999999,0,9999999999,0,-9999999999,0
```

This represents:
- Level 1: Ask 100.01 x 20, Bid 99.99 x 125
- Level 2: Ask 100.02 x 120, Bid 99.98 x 200
- Level 3: Ask 100.025 x 50, Bid 99.97 x 200
- Level 4: Ask 100.03 x 90, Bid (empty)
- Level 5: Ask (empty), Bid (empty)

## Price Convention

LOBSTER stores prices as integers: `dollar_price * 10000`

| LOBSTER Price | Dollar Price |
|---------------|--------------|
| 999900 | $99.99 |
| 1000000 | $100.00 |
| 1000100 | $100.01 |

## Usage

Run the simulator with sample data:

```bash
./lob_sim replay data/sample_lobster_messages.csv --validate data/sample_lobster_book.csv
```

Run with full AAPL data:

```bash
./lob_sim replay data/AAPL_2012-06-21_34200000_57600000_message_10.csv
```
