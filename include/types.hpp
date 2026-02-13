// include/types.hpp
#ifndef TYPES_HPP
#define TYPES_HPP

#include <cstdint>

/**
 * @file types.hpp
 * @brief Core type aliases and enums for the order book.
 *
 * Uses integer types for precise arithmetic - never use floats for prices.
 */

/// @brief Price in integer ticks (dollar × 10000, e.g., $99.99 = 999900).
using Price = int64_t;

/// @brief Unique identifier for an order.
using OrderId = uint64_t;

/// @brief Order quantity in shares/contracts.
using Quantity = uint32_t;

/// @brief Timestamp as nanoseconds since epoch or sequence number.
using Timestamp = uint64_t;

/**
 * @brief Order side (direction).
 */
enum class Side {
  BID,  ///< buy order
  ASK   ///< sell order
};

#endif // TYPES_HPP
