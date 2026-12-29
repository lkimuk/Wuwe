#pragma once

#include <string>

namespace wuwe::agent::core::feedback {

// Shared classification only. Automatic outcomes are not human responses.
enum class feedback_kind {
  positive,
  negative,
  correction,
  preference,
  outcome,
};

[[nodiscard]] inline std::string to_string(feedback_kind value) {
  switch (value) {
    case feedback_kind::positive:
      return "positive";
    case feedback_kind::negative:
      return "negative";
    case feedback_kind::correction:
      return "correction";
    case feedback_kind::preference:
      return "preference";
    case feedback_kind::outcome:
      return "outcome";
  }
  return "unknown";
}

} // namespace wuwe::agent::core::feedback

namespace wuwe::agent::core {
using feedback::feedback_kind;
using feedback::to_string;
} // namespace wuwe::agent::core

// Keep the original spelling without importing unrelated core overloads.
namespace wuwe::agent::learning {
using core::feedback::feedback_kind;
using core::feedback::to_string;
} // namespace wuwe::agent::learning
