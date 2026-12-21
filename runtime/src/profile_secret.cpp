#include "profile_secret.hpp"
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <wincrypt.h>
#endif

namespace wuwe::runtime {
namespace {
QByteArray transform(QByteArray input, QByteArray context, bool protect) {
#ifdef Q_OS_WIN
  if (input.isEmpty() || input.size() > 65536) return {};
  DATA_BLOB source{static_cast<DWORD>(input.size()), reinterpret_cast<BYTE*>(input.data())};
  DATA_BLOB entropy{static_cast<DWORD>(context.size()), reinterpret_cast<BYTE*>(context.data())};
  DATA_BLOB output{};
  const bool ok = protect
    ? CryptProtectData(&source, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)
    : CryptUnprotectData(&source, nullptr, &entropy, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output);
  if (!ok) return {};
  QByteArray result(reinterpret_cast<const char*>(output.pbData), output.cbData);
  SecureZeroMemory(output.pbData, output.cbData);
  LocalFree(output.pbData);
  return result;
#else
  Q_UNUSED(input); Q_UNUSED(context); Q_UNUSED(protect);
  return {}; // Never silently downgrade to plaintext.
#endif
}
} // namespace

QString protect_key(const QString& key, const QByteArray& context) {
  return QString::fromLatin1(transform(key.toUtf8(), context, true).toBase64());
}

QByteArray unprotect_key(const QString& encrypted, const QByteArray& context) {
  return transform(QByteArray::fromBase64(encrypted.toLatin1(), QByteArray::AbortOnBase64DecodingErrors), context, false);
}
} // namespace wuwe::runtime
