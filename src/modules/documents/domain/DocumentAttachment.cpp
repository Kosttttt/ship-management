#include "modules/documents/domain/DocumentAttachment.h"

#include <QCoreApplication>

namespace {

QString translated(const char* text)
{
    return QCoreApplication::translate("DocumentAttachment", text);
}

} // namespace

QString DocumentAttachmentLimits::formatSize(qint64 sizeBytes)
{
    constexpr qint64 kKilobyte = 1024;
    constexpr qint64 kMegabyte = 1024 * kKilobyte;

    if (sizeBytes >= kMegabyte) {
        // One decimal place: "1.4 MB" says enough, and "1.43 MB" says it
        // about a number nobody is going to act on.
        return translated("%1 MB").arg(static_cast<double>(sizeBytes) / kMegabyte, 0, 'f', 1);
    }
    if (sizeBytes >= kKilobyte) {
        return translated("%1 KB").arg((sizeBytes + kKilobyte - 1) / kKilobyte);
    }
    return translated("%1 bytes").arg(sizeBytes);
}

QString DocumentAttachmentLimits::refusalFor(qint64 sizeBytes, const QString& fileName)
{
    if (sizeBytes <= 0) {
        // Not pedantry: a 0-byte file is almost always a half-finished copy
        // or a file still being written by another program, and attaching it
        // would put an empty form into a manual that looks like a form.
        return translated("'%1' is empty, so there is nothing to attach.").arg(fileName);
    }
    if (sizeBytes > kMaxBytes) {
        // §1.3's words, including what to do instead — a refusal that only
        // says no leaves somebody stuck.
        return translated(
                   "This file is %1. Files up to %2 can be attached — a large drawing can be "
                   "kept outside the program and its location noted on the page.")
            .arg(formatSize(sizeBytes), formatSize(kMaxBytes));
    }
    return QString();
}
