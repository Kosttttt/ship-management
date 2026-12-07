#pragma once

#include <QWidget>

class DocumentRegisterModel;
class DocumentRegisterFilter;
class QAbstractItemModel;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableView;

// **The register** (document-control-register-spec.md §3.7): the table of
// every document in the selected library, with a filter row above it and
// Export CSV… beside it.
//
// It replaces the middle column while the Register button is pressed, rather
// than opening a window of its own: it is a way of looking at the library
// that is already selected, and a separate window would be a second place
// where "which library" could be out of step with the tree.
//
// "This is the 'list of controlled documents' Port State Control compares
// with what is on board" — which is why Export CSV… is here and not only in
// step 6's printed output.
class DocumentRegisterView : public QWidget
{
    Q_OBJECT

public:
    explicit DocumentRegisterView(QWidget* parent = nullptr);

    // The rows are set on this model by whoever read them; the view re-fills
    // its own filter choices from whatever is in it, so a department that has
    // just been renamed cannot be left behind in a drop-down.
    DocumentRegisterModel* model() const { return m_model; }

    // What the table is actually showing: the filter over the model, in the
    // order and the selection on screen. What Export CSV… writes (§3.7).
    QAbstractItemModel* shownModel() const;

    // Fills the table and the filter choices.
    void refresh(const QString& libraryName);

    // **Opened already narrowed to what is due**
    // (step4-followups-spec.md §6): the attention line's View button on a
    // document row opens the register showing only the reviews that are due
    // or overdue, which is the list the reader pressed View to see.
    void showReviewsDue();

signals:
    // Double-click opens the document (§3.7).
    void documentChosen(const QString& documentId);

    // Export CSV… — the screen owns the file dialog and the writing, because
    // choosing where a file goes is not a table's business.
    void exportRequested();

private:
    void applyFilters();
    void refillChoices();

    QLabel*     m_heading = nullptr;
    QLineEdit*  m_text    = nullptr;
    QComboBox*  m_kind    = nullptr;
    QComboBox*  m_owner   = nullptr;
    QComboBox*  m_status  = nullptr;
    QComboBox*  m_review  = nullptr;
    QPushButton* m_export = nullptr;
    QTableView* m_table   = nullptr;

    DocumentRegisterModel*  m_model  = nullptr;
    DocumentRegisterFilter* m_filter = nullptr;
};
