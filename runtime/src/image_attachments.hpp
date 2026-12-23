#pragma once

#include "runtime_controller.hpp"
#include <QBuffer>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QMimeData>

// Keep image codecs and clipboard access in the desktop, not the Core SDK.
class ImageAttachments final : public QObject {
  Q_OBJECT
public:
  explicit ImageAttachments(wuwe::runtime::controller& agent) : agent_(agent) {}

  Q_INVOKABLE QStringList filters() const {
    QStringList patterns;
    const auto formats = QImageReader::supportedImageFormats();
    for (const auto& suffix : {"png", "jpg", "jpeg", "webp", "gif", "bmp"})
      if (formats.contains(suffix)) patterns << "*." + QString::fromLatin1(suffix);
    return {tr("Images (%1)").arg(patterns.join(' '))};
  }

  Q_INVOKABLE QString addFile(const QUrl& url) {
    const auto path = url.toLocalFile();
    if (!url.isLocalFile() || !url.host().isEmpty() || path.startsWith("//") ||
        path.startsWith(QLatin1Char('\\')) || !QFileInfo(path).isAbsolute() || !QFileInfo(path).isFile())
      return tr("Choose a local image file.");
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly) || input.size() > 20 * 1024 * 1024)
      return tr("Cannot open image. Choose a file up to 20 MB.");
    QImageReader reader(&input);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    const auto format = reader.format().toLower();
    if (format != "jpeg" && format != "png" && format != "webp" && format != "gif" && format != "bmp")
      return tr("This image format is not supported. Try PNG or JPEG.");
    if (!validSize(reader.size())) return tr("Invalid image or resolution too high.");
    return stage(reader.read());
  }

  Q_INVOKABLE bool hasClipboardImage() const {
    const auto* mime = QGuiApplication::clipboard()->mimeData();
    return mime && mime->hasImage();
  }
  Q_INVOKABLE QString paste() { return stage(QGuiApplication::clipboard()->image()); }

private:
  static bool validSize(QSize size) {
    return !size.isEmpty() && qint64(size.width()) * size.height() <= 32000000;
  }
  QString stage(QImage image) {
    if (!validSize(image.size())) return tr("Invalid image or resolution too high.");
    if (image.width() > 2048 || image.height() > 2048)
      image = image.scaled(2048, 2048, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    // Re-encode only pixels; never forward file paths, EXIF or original metadata.
    image = image.convertToFormat(image.hasAlphaChannel() ? QImage::Format_RGBA8888 : QImage::Format_RGB888);
    const QImage pixels(image.constBits(), image.width(), image.height(), image.bytesPerLine(), image.format());
    QBuffer png;
    if (!png.open(QIODevice::WriteOnly) || !pixels.save(&png, "PNG") || !agent_.stageImage(png.data()))
      return tr("Cannot attach image. Check storage and the limit of 8 images or 20 MB per message.");
    return {};
  }
  wuwe::runtime::controller& agent_;
};
