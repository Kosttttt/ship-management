#pragma once

#include "DocumentHistoryTestSupport.h"

// The few things the step 3 suites need on top of the module's shared stack
// (document-attachments-search-spec.md §3).
//
// The stack itself is DocumentHistoryTestSupport::Stack, which already holds
// the attachments, the versions, the sets and the search index — there is one
// module and it has one stack, and a second copy of it here would be a second
// thing to keep in step.
namespace DocumentAttachmentTestSupport {

using DocumentHistoryTestSupport::paragraph;
using DocumentHistoryTestSupport::Stack;

// Bytes that are recognisably themselves, so a test can tell one file from
// another and prove that a restore handed back the right one.
inline QByteArray fileOf(const QString& marker, int sizeBytes = 64)
{
    QByteArray data = marker.toUtf8();
    while (data.size() < sizeBytes) {
        data.append(static_cast<char>('a' + (data.size() % 26)));
    }
    return data;
}

// A company Collection space with one page, published once — the starting
// point of most of these tests, because an attachment only becomes
// interesting once there is a published revision for it to be in or out of.
struct PublishedPage {
    QString spaceId;
    QString pageId;
};

inline bool makePublishedCollectionPage(DocumentHistoryTestSupport::Stack& s,
                                        const QString&                     spaceName,
                                        const QString& pageTitle, PublishedPage* made)
{
    if (!s.spaces.createCompanySpace(spaceName, SpaceKind::Collection, QString(),
                                     &made->spaceId)) {
        return false;
    }
    if (!s.pages.create(made->spaceId, QString(), pageTitle, &made->pageId)) {
        return false;
    }
    if (!s.pages.saveDraft(made->pageId, pageTitle,
                           paragraph(QStringLiteral("The first text of the page.")))) {
        return false;
    }
    return s.publisher.publishPage(made->pageId, QStringLiteral("First issue"));
}

} // namespace DocumentAttachmentTestSupport
