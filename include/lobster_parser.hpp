// include/lobster_parser.hpp
#ifndef LOBSTER_PARSER_HPP
#define LOBSTER_PARSER_HPP

#include "types.hpp"
#include "order_book.hpp"

#include <string>
#include <vector>
#include <optional>

/**
 * @brief Event types in LOBSTER message format.
 */
enum class LobsterEventType {
  SUBMISSION = 1,       ///< new limit order
  PARTIAL_CANCEL = 2,   ///< partial deletion of a limit order
  DELETION = 3,         ///< total deletion of a limit order
  VISIBLE_EXECUTION = 4,///< execution of a visible limit order
  HIDDEN_EXECUTION = 5, ///< execution of a hidden limit order
  TRADING_HALT = 7      ///< trading halt indicator
};

/**
 * @brief A parsed LOBSTER message.
 *
 * Represents a single row from a LOBSTER message file.
 */
struct LobsterMessage {
  double timestamp;       ///< seconds since midnight (with decimal precision)
  LobsterEventType type;  ///< event type
  OrderId order_id;       ///< unique order reference number
  Quantity size;          ///< number of shares
  Price price;            ///< dollar price * 10000
  Side side;              ///< BID or ASK (derived from direction field)

  /**
   * @brief Check if this is a trading halt message.
   * @return true if this is a halt/quote/resume message
   */
  bool is_trading_halt() const { return type == LobsterEventType::TRADING_HALT; }
};

/**
 * @brief A single level in a LOBSTER orderbook snapshot.
 */
struct LobsterBookLevel {
  Price ask_price;
  Quantity ask_size;
  Price bid_price;
  Quantity bid_size;
};

/**
 * @brief A complete LOBSTER orderbook snapshot (one row from orderbook file).
 */
struct LobsterBookSnapshot {
  std::vector<LobsterBookLevel> levels;
};

/**
 * @brief Parser for LOBSTER format market data files.
 *
 * LOBSTER (Limit Order Book System - The Efficient Reconstructor) is a
 * standard format for academic order book research. This parser reads
 * both message files (events) and orderbook files (snapshots).
 *
 * Price convention: LOBSTER stores prices as dollar * 10000, which we
 * keep as-is since our Price type is integer-based.
 */
class LobsterParser {
public:
  LobsterParser() = default;

  /**
   * @brief Parse a LOBSTER message file.
   *
   * Reads all messages from a CSV file. Each row contains:
   * timestamp, event_type, order_id, size, price, direction
   *
   * @param filepath Path to the message CSV file
   * @return Vector of parsed messages, or empty on error
   */
  std::vector<LobsterMessage> parse_message_file(const std::string& filepath);

  /**
   * @brief Parse a single line from a LOBSTER message file.
   * @param line A CSV line from the message file
   * @return Parsed message, or nullopt if parse failed or is trading halt
   */
  std::optional<LobsterMessage> parse_message_line(const std::string& line);

  /**
   * @brief Parse a LOBSTER orderbook snapshot file.
   *
   * Each row contains: ask_price_1, ask_size_1, bid_price_1, bid_size_1, ...
   * repeated for each level.
   *
   * @param filepath Path to the orderbook CSV file
   * @param num_levels Number of levels in the file (e.g., 10)
   * @return Vector of snapshots (one per row), or empty on error
   */
  std::vector<LobsterBookSnapshot> parse_book_file(const std::string& filepath,
                                                   size_t num_levels);

  /**
   * @brief Parse a single line from a LOBSTER orderbook file.
   * @param line A CSV line from the orderbook file
   * @param num_levels Number of levels expected
   * @return Parsed snapshot, or nullopt if parse failed
   */
  std::optional<LobsterBookSnapshot> parse_book_line(const std::string& line,
                                                     size_t num_levels);

  /**
   * @brief Apply a LOBSTER message to an order book.
   *
   * Translates the LOBSTER event type to the appropriate order book operation.
   * Note: This does NOT use the matching engine -- LOBSTER data already
   * reflects post-match state, so we just replay the events directly.
   *
   * @param msg The message to apply
   * @param book The order book to modify
   * @return true if successfully applied, false if operation failed
   */
  bool apply_message(const LobsterMessage& msg, OrderBook& book);

  /**
   * @brief Compare order book state against a LOBSTER snapshot.
   *
   * Useful for validating that our replay produces the correct book state.
   *
   * @param book The order book to validate
   * @param snapshot The expected state from LOBSTER
   * @param num_levels Number of levels to compare
   * @return true if book matches snapshot, false otherwise
   */
  bool validate_book(const OrderBook& book,
                     const LobsterBookSnapshot& snapshot,
                     size_t num_levels) const;

  /// @brief Get the number of messages successfully parsed.
  size_t messages_parsed() const { return messages_parsed_; }

  /// @brief Get the number of parse errors encountered.
  size_t parse_errors() const { return parse_errors_; }

  /// @brief Reset statistics counters.
  void reset_stats() { messages_parsed_ = 0; parse_errors_ = 0; }

private:
  size_t messages_parsed_ = 0;
  size_t parse_errors_ = 0;

  /**
   * @brief Convert LOBSTER direction to Side enum.
   * @param direction 1 for buy, -1 for sell
   * @return Side::BID or Side::ASK
   */
  static Side direction_to_side(int direction);

  /**
   * @brief Convert Side enum to LOBSTER direction.
   * @param side BID or ASK
   * @return 1 for buy, -1 for sell
   */
  static int side_to_direction(Side side);
};

#endif // LOBSTER_PARSER_HPP
