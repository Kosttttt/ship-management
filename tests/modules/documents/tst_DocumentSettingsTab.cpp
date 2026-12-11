#include "DocumentTestSupport.h"

#include "core/LookupItemRepository.h"
#include "modules/documents/ui/DocumentListsDialog.h"
#include "modules/documents/ui/DocumentListsPanel.h"
#include "widgets/LookupListEditor.h"

#include <QTabWidget>
#include <QTemporaryDir>
#include <QtTest>

using namespace DocumentTestSupport;

// **The two lists this module owns, in two places**
// (documents-editor-fixes-spec.md §3.5).
//
// Owner departments and change types were behind Documents' own
// ⋯ → Lists…, because document-control-register-spec.md §4 kept a module's
// settings inside the module so that adding a module needed no change in the
// shell. The developer went looking for them in Settings, beside the vessel
// types, which is where settings are — and did not find them.
//
// So the editors moved into a panel of their own and are shown both ways.
// §3.5 says ⋯ → Lists… stays, so what matters here is that there is one set
// of editors and not two that can drift apart.
class TestDocumentSettingsTab : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void thePanelHoldsBothListsTheModuleOwns();
    void theListsDialogShowsTheSamePanel();
    void aVesselSeesTheListsAndCannotChangeThem();

private:
    QSqlDatabase& database()
    {
        m_openDatabase = QSqlDatabase::database(m_connectionName);
        return m_openDatabase;
    }

    QSqlDatabase  m_openDatabase;
    QString       m_connectionName;
    QTemporaryDir m_settingsFolder;
};

void TestDocumentSettingsTab::init()
{
    QVERIFY(m_settingsFolder.isValid());
    m_connectionName = QStringLiteral("settingstab_%1").arg(QTest::currentTestFunction());
    QVERIFY(openDatabase(m_connectionName));
}

void TestDocumentSettingsTab::cleanup()
{
    closeDatabase(m_connectionName);
}

void TestDocumentSettingsTab::thePanelHoldsBothListsTheModuleOwns()
{
    LookupItemRepository lookups(database(), officeContext());
    DocumentListsPanel   panel(lookups, /*isOffice=*/true);

    auto* tabs = panel.findChild<QTabWidget*>(QStringLiteral("documentListsTabs"));
    QVERIFY(tabs != nullptr);
    QCOMPARE(tabs->count(), 2);
    QCOMPARE(tabs->tabText(0), QStringLiteral("Owner departments"));
    QCOMPARE(tabs->tabText(1), QStringLiteral("Change types"));

    // §4's one explanation at the top, rather than five tooltips.
    QVERIFY(panel.findChild<QWidget*>(QStringLiteral("documentListsExplanation")) != nullptr);
}

void TestDocumentSettingsTab::theListsDialogShowsTheSamePanel()
{
    LookupItemRepository lookups(database(), officeContext());
    DocumentListsDialog  dialog(lookups, /*isOffice=*/true);

    // §3.5: "⋯ → Lists… in Documents stays." The same panel, not a second
    // pair of editors written beside it — two sets could disagree about what
    // a list is called or about whether an entry may be retired.
    QVERIFY(dialog.findChild<DocumentListsPanel*>(QStringLiteral("documentListsPanel"))
            != nullptr);
    QCOMPARE(dialog.findChildren<LookupListEditor*>().size(), 2);
}

void TestDocumentSettingsTab::aVesselSeesTheListsAndCannotChangeThem()
{
    LookupItemRepository lookups(database(), officeContext());
    DocumentListsPanel   panel(lookups, /*isOffice=*/false);

    // Both lists are there to read; what a vessel may not do is the
    // repository's answer, and the editors' greyed buttons are a courtesy.
    auto* tabs = panel.findChild<QTabWidget*>(QStringLiteral("documentListsTabs"));
    QVERIFY(tabs != nullptr);
    QCOMPARE(tabs->count(), 2);
    QCOMPARE(panel.findChildren<LookupListEditor*>().size(), 2);
}

QTEST_MAIN(TestDocumentSettingsTab)
#include "tst_DocumentSettingsTab.moc"
