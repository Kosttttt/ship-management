#pragma once

#include "modules/documents/data/DocumentSearchQuery.h"

#include <QList>
#include <QString>
#include <QWidget>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

// The search box at the top of the left panel, and its results
// (document-attachments-search-spec.md §2.1).
//
// Typing at least two characters and pressing Enter searches every space this
// installation can see; Clear goes back to the tree. The results replace the
// tree rather than opening beside it, because a result is a way of getting to
// a page and the tree is the other one.
//
// **The tooltip says what is not searched.** Not pedantry: somebody who
// searches for a phrase they know is inside an attached PDF and finds nothing
// will otherwise conclude the phrase is not in the manual (§2.2).
class DocumentSearchPanel : public QWidget
{
    Q_OBJECT

public:
    DocumentSearchPanel(DocumentSearchQuery& search, QWidget* parent = nullptr);

    // Puts the trail on each result — "SMS Manual › Chapter 5" — which only
    // the screen that owns the spaces and the tree can work out.
    void setTrailResolver(const std::function<QString(const DocumentSearchQuery::Hit&)>& trail);

signals:
    // A result was clicked: open that page, with the words highlighted.
    void resultChosen(const QString& spaceId, const QString& pageId, const QString& words);

    // Clear — back to the tree.
    void cleared();

private:
    void runSearch();
    void clearResults();

    DocumentSearchQuery& m_search;

    QLineEdit*   m_box     = nullptr;
    QPushButton* m_button  = nullptr;
    QPushButton* m_clear   = nullptr;
    QLabel*      m_summary = nullptr;
    QListWidget* m_results = nullptr;

    std::function<QString(const DocumentSearchQuery::Hit&)> m_trail;
    QList<DocumentSearchQuery::Hit>                         m_hits;
};
