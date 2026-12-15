#pragma once

#include "modules/documents/domain/DocumentSpace.h"

#include <QObject>
#include <QString>

class QMenu;

// **Copy reference**, the menu item and what it puts on the clipboard
// (documents-polish-before-import-spec.md §2).
//
// The wording is DocumentReference's, in the domain, because four menus ask
// for it and they must all read the same. This is the piece that knows how
// to *offer* it: it adds the item to a menu, writes the clipboard, and says
// "Copied" so the reader can see that something happened — a copy with no
// acknowledgement is indistinguishable from a click that missed.
class DocumentReferenceCopier : public QObject
{
    Q_OBJECT

public:
    // `noticeHost` is any widget on the screen, used only to find the
    // window's status bar for §2's brief "Copied" note. Null is fine —
    // nothing is shown and the copy still happens, which is what a test
    // with no window gets.
    explicit DocumentReferenceCopier(QWidget* noticeHost, QObject* parent = nullptr);

    // What is being cited. Set whenever the page on screen changes, so the
    // item is correct before any menu opens — the mistake §3.2 of the fixes
    // round was about (a value set only when a menu opened was a value the
    // other route never set).
    void setDocument(const DocumentSpace& document);

    // The part of it. `sectionNumber` is the page's own computed number and
    // `itemTitle` its title; a Manual also offers the heading under the
    // cursor, which the caller passes separately because only the editor
    // knows where the cursor is.
    void setPart(const QString& sectionNumber, const QString& itemTitle);

    // Adds "Copy reference" at the top of `menu`, citing the heading number
    // given — or, when that is empty, the part set above. Does nothing when
    // there is no document.
    void addItemTo(QMenu* menu, const QString& headingNumber = QString());

    // The text that would be copied, for a test and for the item's tooltip,
    // which shows the reader exactly what they are about to get.
    QString referenceText(const QString& headingNumber = QString()) const;

signals:
    // "Copied" for the status line. Carries the text, so a screen may show
    // what was copied rather than only that something was.
    void copied(const QString& text);

private:
    // §2: "A brief 'Copied' note in the status line." A copy with no
    // acknowledgement is indistinguishable from a click that missed.
    void showNotice(const QString& text) const;

    QWidget*      m_noticeHost = nullptr;
    DocumentSpace m_document;
    QString       m_sectionNumber;
    QString       m_itemTitle;
};
