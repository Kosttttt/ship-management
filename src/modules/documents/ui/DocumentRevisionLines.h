#pragma once

#include <QHash>
#include <QString>

struct DocumentPageState;
class DocumentRevisionStore;
class LookupItemRepository;

// **The one revision line, composed once**
// (document-control-register-spec.md §3.2): `Rev 3 · Content · effective
// 15 Mar 2027`, shown in the page header, the document overview and the File
// document's view.
//
// The spec's reason for keeping the wording in one place is that six screens
// show a revision line and "a seventh that worded it differently would be a
// document that reads as two different revisions depending on where you
// look". DocumentRevisionLine (domain) decides the words; this looks up the
// two facts they are made of — the latest revision, and what its change type
// is called — and hands each view a finished string.
//
// In ui/ rather than service/ because composing a line of display text is
// formatting, which is a thing the UI layer may do (CLAUDE.md §4 rule 3); it
// decides nothing.
class DocumentRevisionLines
{
public:
    DocumentRevisionLines(DocumentRevisionStore& revisions, LookupItemRepository& lookups);

    // The document's own latest revision — a Manual's, or a File document's.
    // **Empty when nothing has been published**, which is the caller's cue to
    // say so in words rather than show an empty line.
    QString forDocument(const QString& documentId);

    // A page: its own revision in a Collection, the manual's number in a
    // Manual (DocumentPageState::displayNumber()). Empty when the page has
    // never been published.
    QString forPage(const DocumentPageState& state);

    QString errorString() const { return m_errorString; }

private:
    // The change types by id, read once and kept: every line on the screen
    // wants the same handful of names, and a retired one still has to be
    // shown (§4).
    const QHash<QString, QString>& changeTypeNames();

    DocumentRevisionStore& m_revisions;
    LookupItemRepository&  m_lookups;

    QHash<QString, QString> m_changeTypes;
    bool                    m_changeTypesRead = false;
    QString                 m_errorString;
};
