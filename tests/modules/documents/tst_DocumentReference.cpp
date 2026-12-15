#include "modules/documents/domain/DocumentReference.h"

#include <QtTest>

// **The text that goes on the clipboard**
// (documents-polish-before-import-spec.md §2).
//
// One function, tested on its own, because four menus ask it the same
// question and the answer has to read identically from all four. The menus
// themselves are checked in tst_DocumentCopyReference, which presses them.
class TestDocumentReference : public QObject
{
    Q_OBJECT

private slots:
    void aManualSectionIsCitedByItsNumber();
    void aHeadingInsideASectionCarriesTheFullNumber();
    void aDocumentWithoutANumberHasNoEmptyBrackets();
    void aCollectionPageIsCitedByItsName();
    void aFileDocumentIsCitedByItsName();
    void theDocumentItselfIsJustItsName();
    void surroundingSpaceIsNotCopiedAlong();
};

// §2: "Document title, then the document number in brackets **if it has
// one**, then `§` and the computed number."
void TestDocumentReference::aManualSectionIsCitedByItsNumber()
{
    QCOMPARE(DocumentReference::text(SpaceKind::Manual,
                                     QStringLiteral("Safety Management Manual"),
                                     QStringLiteral("SMM-01"), QStringLiteral("4.3"),
                                     QStringLiteral("Mooring")),
             QString::fromUtf8("Safety Management Manual (SMM-01) §4.3"));
}

// §2: "on a section's **title** gives the section's own number (`§4.3`)" —
// and a heading inside it gives the longer one, which is what the editor's
// own numbers read.
void TestDocumentReference::aHeadingInsideASectionCarriesTheFullNumber()
{
    QCOMPARE(DocumentReference::text(SpaceKind::Manual,
                                     QStringLiteral("Safety Management Manual"),
                                     QStringLiteral("SMM-01"), QStringLiteral("4.3.2"),
                                     QStringLiteral("Snap-back zones")),
             QString::fromUtf8("Safety Management Manual (SMM-01) §4.3.2"));
}

// The number is optional on purpose (document-control-register-spec.md §2),
// so a document that has none must not be cited as "Deck Manual () §1".
void TestDocumentReference::aDocumentWithoutANumberHasNoEmptyBrackets()
{
    QCOMPARE(DocumentReference::text(SpaceKind::Manual, QStringLiteral("Deck Manual"),
                                     QString(), QStringLiteral("1"), QStringLiteral("General")),
             QString::fromUtf8("Deck Manual §1"));
}

// §2: "Collections and File documents have no numbers: their item reads
// `Circulars (CIR) — \"Ballast water exchange\"`".
void TestDocumentReference::aCollectionPageIsCitedByItsName()
{
    QCOMPARE(DocumentReference::text(SpaceKind::Collection, QStringLiteral("Circulars"),
                                     QStringLiteral("CIR"), QString(),
                                     QStringLiteral("Ballast water exchange")),
             QString::fromUtf8("Circulars (CIR) — “Ballast water exchange”"));
}

void TestDocumentReference::aFileDocumentIsCitedByItsName()
{
    QCOMPARE(DocumentReference::text(SpaceKind::File, QStringLiteral("Fleet Instructions"),
                                     QStringLiteral("FI-07"), QString(),
                                     QStringLiteral("Fleet Instruction 01")),
             QString::fromUtf8("Fleet Instructions (FI-07) — “Fleet Instruction 01”"));
}

// Right-clicking a document row, rather than something inside it.
void TestDocumentReference::theDocumentItselfIsJustItsName()
{
    QCOMPARE(DocumentReference::text(SpaceKind::Manual,
                                     QStringLiteral("Safety Management Manual"),
                                     QStringLiteral("SMM-01"), QString(), QString()),
             QStringLiteral("Safety Management Manual (SMM-01)"));
}

// Titles are free text the office typed, and a trailing space pasted into an
// email is a trailing space somebody has to notice and delete.
void TestDocumentReference::surroundingSpaceIsNotCopiedAlong()
{
    QCOMPARE(DocumentReference::text(SpaceKind::Manual, QStringLiteral("  Deck Manual  "),
                                     QStringLiteral("  DM-1 "), QStringLiteral(" 2.1 "),
                                     QString()),
             QString::fromUtf8("Deck Manual (DM-1) §2.1"));
}

QTEST_APPLESS_MAIN(TestDocumentReference)
#include "tst_DocumentReference.moc"
