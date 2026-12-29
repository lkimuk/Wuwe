#include "runtime_plan_projection.hpp"
#include "runtime_plan_snapshot.hpp"

#include <QJsonArray>
#include <QString>

namespace wuwe::runtime::plans {
namespace {
using json = nlohmann::json;
using namespace agent::planning;

// Match JSON Schema maxLength (Unicode scalars), not QString's UTF-16 length.
std::string clean(const QString& text, int limit = title_limit) {
  if (text.size() > 2 * limit)
    return {};
  const auto trimmed = text.trimmed();
  if (trimmed.isEmpty() || !trimmed.isValidUtf16())
    return {};
  const auto points = trimmed.toUcs4();
  if (points.size() > limit)
    return {};
  for (auto point : points) {
    const auto category = QChar::category(point);
    if (category == QChar::Other_Control || category == QChar::Other_Format ||
        category == QChar::Separator_Line || category == QChar::Separator_Paragraph)
      return {};
  }
  return trimmed.toStdString();
}

QVariantMap to_map(const std::optional<task_progress>& plan) {
  if (!plan)
    return {};
  QVariantList steps;
  for (const auto& step : plan->steps())
    steps.append(QVariantMap { { "title", QString::fromStdString(step.title) },
      { "status", QString::fromStdString(to_string(step.status)) } });
  return { { "goal", QString::fromStdString(plan->goal()) }, { "steps", steps } };
}
} // namespace

std::string label(const json& raw, int limit) {
  if (!raw.is_string())
    return {};
  const auto& bytes = raw.get_ref<const std::string&>();
  if (bytes.size() > 4u * limit)
    return {};
  return clean(QString::fromStdString(bytes), limit);
}

json snapshot(const task_progress& value) {
  auto steps = json::array();
  for (const auto& step : value.steps())
    steps.push_back({ { "title", step.title }, { "status", to_string(step.status) } });
  return { { "goal", value.goal() }, { "steps", std::move(steps) } };
}

std::optional<task_progress> decode(const json& value) {
  if (!value.contains("goal") || !value.contains("steps"))
    return {};
  const auto& rows = value.at("steps");
  if (!rows.is_array() || rows.size() > task_progress::max_steps)
    return {};
  std::vector<progress_step> steps;
  for (const auto& row : rows) {
    if (!row.contains("title") || !row.contains("status") || !row.at("status").is_string())
      return {};
    const auto state = plan_step_status_from_string(row.at("status").get_ref<const std::string&>());
    if (!state)
      return {};
    steps.push_back({ label(row.at("title")), *state });
  }
  return task_progress::restore(label(value.at("goal")), std::move(steps));
}

QVariantMap project(const json& event) {
  return to_map(decode(event));
}

QVariantMap project(const QJsonObject& saved) {
  const auto rows = saved.value("steps").toArray();
  if (rows.size() > static_cast<qsizetype>(task_progress::max_steps))
    return {};
  std::vector<progress_step> steps;
  for (const auto& row : rows) {
    const auto item = row.toObject();
    const auto state = plan_step_status_from_string(item.value("status").toString().toStdString());
    if (!state)
      return {};
    steps.push_back({ clean(item.value("title").toString()), *state });
  }
  return to_map(task_progress::restore(clean(saved.value("goal").toString()), std::move(steps)));
}
} // namespace wuwe::runtime::plans
