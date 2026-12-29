#pragma once

#include <QJsonObject>
#include <QVariantMap>
#include <nlohmann/json_fwd.hpp>

namespace wuwe::runtime::plans {
[[nodiscard]] QVariantMap project(const nlohmann::json& event);
[[nodiscard]] QVariantMap project(const QJsonObject& saved);
} // namespace wuwe::runtime::plans
