#pragma once

#include "app/AlertProvider.h"
#include "core/InstallationContext.h"

class DocumentLibraryScope;
class DocumentRegisterReader;

// The documents module's answer to "what needs attention, per vessel"
// (document-control-register-spec.md §3.6, alerts-spec.md §4): the documents
// whose review is **overdue or due within 30 days**.
//
// It counts through DocumentRegisterReader, which is the same read the
// register draws — so the badge, the banner and the register can never
// disagree about whether a document is due.
//
// **Company documents are reported under the Company library.** §3.6 asked
// whether `AlertProvider` could express a count that belongs to no vessel
// without changing `app/`, and it can: an empty vessel id is this module's
// settled word for the Company library everywhere else (DocumentSpace,
// DocumentFolder, DocumentLibrary), and the banner shows the name it is given
// and takes an empty id to mean "do not change the selected vessel". So no
// interface change was needed and none was made.
class DocumentReviewAlertProvider : public AlertProvider
{
public:
    DocumentReviewAlertProvider(DocumentLibraryScope&   scope,
                                DocumentRegisterReader& reader,
                                const InstallationContext& installation);

    QList<VesselAttentionCount> attentionByVessel() const override;

    // step4-followups-spec.md §6: "1 document review" / "2 document
    // reviews". Before it, step 4's reviews were counted in the attention
    // line as certificates, which is why the developer "did not see" the
    // review alert.
    QString itemNoun(int count) const override;

private:
    // Which libraries this installation may see — the whole fleet plus
    // Company at the office, one vessel plus Company at sea (§4 of the
    // library spec). Not const: it records its own error string.
    DocumentLibraryScope&   m_scope;
    DocumentRegisterReader& m_reader;

    // By value, never by reference — see InstallationContext.h.
    InstallationContext m_installation;
};
