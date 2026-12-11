#pragma once

#include <QLabel>
#include <QStringList>

// **The trail across the top of the middle column** —
// `Company › Deck › Mooring` (document-library-spec.md §5).
//
// All three of the middle column's views show one: a page, a File document
// and the overview. Each had built its own bold, word-wrapping label and
// each joined the trail with its own `" › "` — the same four lines and the
// same separator written three times, which is how two of them came to look
// slightly different from the third.
//
// One class, so the separator is in one place and so
// documents-editor-fixes-spec.md §3.2's "one word for one thing" holds for
// punctuation too. Also part of §4: it took DocumentPageView back under
// CLAUDE.md §9's size.
class DocumentTrailLabel : public QLabel
{
    Q_OBJECT

public:
    // `objectName` so a test can find this view's own trail; `bold` because
    // the overview says its trail quietly, above a heading that is already
    // the loud line, while a page's trail is the only thing naming where the
    // page is.
    DocumentTrailLabel(const QString& objectName, bool bold, QWidget* parent = nullptr);

    // The trail as the reader sees it. An empty list clears the line.
    void setTrail(const QStringList& trail);
};
