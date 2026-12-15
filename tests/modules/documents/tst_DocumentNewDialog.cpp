#include "modules/documents/domain/DocumentWords.h"
#include "modules/documents/ui/DocumentNewDialog.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QtTest>

// **The New document dialog** (documents-polish-before-import-spec.md §4).
//
// What matters is that the dialog *explains*: a Manual publishes as one
// revision and a Collection page by page, and that choice governs how the
// document is revision-controlled for the rest of its life. It used to be
// made from three bare menu items that said nothing.
//
// No database here — the dialog decides nothing and stores nothing. What it
// decides is what the caller then asks DocumentCreation to write, and
// tst_DocumentFirstSection presses that whole path.
class TestDocumentNewDialog : public QObject
{
    Q_OBJECT

private slots:
    void eachKindIsExplainedInTheDialogItself();
    void theHeadingSaysWhereTheDocumentWillGo();
    void aMenuItemPreselectsItsKind();
    void newDocumentItselfPreselectsNothing();
    void createWaitsForAKindAndATitle();
    void theNumberIsOptionalAndTrimmed();

private:
    static QRadioButton* choiceFor(QWidget& dialog, SpaceKind kind)
    {
        return dialog.findChild<QRadioButton*>(
            QStringLiteral("kind%1").arg(static_cast<int>(kind)));
    }

    static QPushButton* createButton(QWidget& dialog)
    {
        return dialog.findChild<QPushButton*>(QStringLiteral("createDocumentButton"));
    }
};

// §4: "Each kind's line is shown in the dialog, not in a tooltip."
void TestDocumentNewDialog::eachKindIsExplainedInTheDialogItself()
{
    DocumentNewDialog dialog(QString(), SpaceKind::Unset, nullptr);

    const QList<QLabel*> labels = dialog.findChildren<QLabel*>();
    QStringList          shown;
    for (QLabel* label : labels) {
        shown << label->text();
    }

    for (SpaceKind kind : {SpaceKind::Manual, SpaceKind::Collection, SpaceKind::File}) {
        QRadioButton* choice = choiceFor(dialog, kind);
        QVERIFY2(choice != nullptr,
                 qPrintable(QStringLiteral("no choice for kind %1").arg(static_cast<int>(kind))));
        QCOMPARE(choice->text(), DocumentWords::kindCapitalised(kind));

        // The words come from DocumentWords, in one place (§4's last bullet),
        // and they are on screen rather than behind a hover.
        const QString explanation = DocumentWords::kindExplanation(kind);
        QVERIFY2(!explanation.isEmpty(), "every kind has an explanation");
        QVERIFY2(shown.contains(explanation),
                 qPrintable(QStringLiteral("not shown: %1").arg(explanation)));
        QVERIFY2(choice->toolTip().isEmpty(),
                 "§4: in the dialog, not in a tooltip");
    }

    // And the explanations really do say the thing that matters — which is
    // how the document publishes.
    QVERIFY(DocumentWords::kindExplanation(SpaceKind::Manual)
                .contains(QStringLiteral("one revision")));
    QVERIFY(DocumentWords::kindExplanation(SpaceKind::Collection)
                .contains(QStringLiteral("its own revision")));
}

void TestDocumentNewDialog::theHeadingSaysWhereTheDocumentWillGo()
{
    DocumentNewDialog inFolder(QStringLiteral("Shipboard manuals"), SpaceKind::Unset, nullptr);
    QCOMPARE(inFolder.windowTitle(), QStringLiteral("New document in 'Shipboard manuals'"));

    // The top level of a library has no folder to name.
    DocumentNewDialog atTop(QString(), SpaceKind::Unset, nullptr);
    QCOMPARE(atTop.windowTitle(), QStringLiteral("New document"));
}

// §4: "The three separate items may stay in the New ▾ menu … but they open
// this same dialog with that kind preselected."
void TestDocumentNewDialog::aMenuItemPreselectsItsKind()
{
    for (SpaceKind kind : {SpaceKind::Manual, SpaceKind::Collection, SpaceKind::File}) {
        DocumentNewDialog dialog(QString(), kind, nullptr);
        QCOMPARE(dialog.kind(), kind);
        QVERIFY(choiceFor(dialog, kind)->isChecked());

        // Still only waiting for a title — the kind is settled.
        QVERIFY(!createButton(dialog)->isEnabled());
        dialog.findChild<QLineEdit*>(QStringLiteral("newDocumentTitle"))
            ->setText(QStringLiteral("Deck Manual"));
        QVERIFY(createButton(dialog)->isEnabled());
    }
}

void TestDocumentNewDialog::newDocumentItselfPreselectsNothing()
{
    DocumentNewDialog dialog(QString(), SpaceKind::Unset, nullptr);
    QCOMPARE(dialog.kind(), SpaceKind::Unset);
    for (SpaceKind kind : {SpaceKind::Manual, SpaceKind::Collection, SpaceKind::File}) {
        QVERIFY2(!choiceFor(dialog, kind)->isChecked(),
                 "New document… leaves the question open");
    }
}

// A Create button that is there to be pressed and then complains is a dialog
// that asked the question badly.
void TestDocumentNewDialog::createWaitsForAKindAndATitle()
{
    DocumentNewDialog dialog(QString(), SpaceKind::Unset, nullptr);
    auto*             create = createButton(dialog);
    auto*             title  = dialog.findChild<QLineEdit*>(QStringLiteral("newDocumentTitle"));
    QVERIFY(create != nullptr);
    QVERIFY(title != nullptr);

    QVERIFY(!create->isEnabled());

    title->setText(QStringLiteral("Deck Manual"));
    QVERIFY2(!create->isEnabled(), "a title with no kind is not enough");

    choiceFor(dialog, SpaceKind::Collection)->setChecked(true);
    QVERIFY(create->isEnabled());
    QCOMPARE(dialog.kind(), SpaceKind::Collection);

    // Whitespace is not a title.
    title->setText(QStringLiteral("   "));
    QVERIFY(!create->isEnabled());
}

void TestDocumentNewDialog::theNumberIsOptionalAndTrimmed()
{
    DocumentNewDialog dialog(QString(), SpaceKind::Manual, nullptr);
    auto*             title  = dialog.findChild<QLineEdit*>(QStringLiteral("newDocumentTitle"));
    auto*             number = dialog.findChild<QLineEdit*>(QStringLiteral("newDocumentNumber"));
    QVERIFY(number != nullptr);

    title->setText(QStringLiteral("  Safety Management Manual  "));
    QCOMPARE(dialog.title(), QStringLiteral("Safety Management Manual"));

    // §4: optional. Nothing typed, nothing stored.
    QVERIFY(dialog.documentNumber().isEmpty());
    QVERIFY2(createButton(dialog)->isEnabled(), "and Create does not wait for it");

    number->setText(QStringLiteral(" SMM-01 "));
    QCOMPARE(dialog.documentNumber(), QStringLiteral("SMM-01"));
}

QTEST_MAIN(TestDocumentNewDialog)
#include "tst_DocumentNewDialog.moc"
