#pragma once
#include <QString>

namespace wuwe::runtime {
QString protect_key(const QString& key, const QByteArray& context);
QByteArray unprotect_key(const QString& encrypted, const QByteArray& context);
} // namespace wuwe::runtime
