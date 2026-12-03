#include "modules/documents/data/DocumentLibraryScope.h"

#include "core/Vessel.h"
#include "core/VesselRepository.h"

DocumentLibraryScope::DocumentLibraryScope(const InstallationContext& installation,
                                           VesselRepository&          vessels)
    : m_installation(installation)
    , m_vessels(vessels)
{
}

bool DocumentLibraryScope::visibleVesselIds(QStringList* ids)
{
    ids->clear();

    QList<Vessel> vessels;
    if (!m_vessels.list(&vessels)) { // active vessels, already scoped
        m_errorString = m_vessels.errorString();
        return false;
    }
    for (const Vessel& vessel : vessels) {
        ids->append(vessel.id);
    }
    return true;
}

bool DocumentLibraryScope::libraries(QList<DocumentLibrary>* libraries)
{
    m_errorString.clear();
    libraries->clear();

    QList<Vessel> vessels;
    if (!m_vessels.list(&vessels)) {
        m_errorString = m_vessels.errorString();
        return false;
    }

    // Always first, and always present: a vessel reads the company's manuals
    // even though it cannot change them (§4).
    DocumentLibrary company;
    company.name = QStringLiteral("Company");
    libraries->append(company);

    for (const Vessel& vessel : vessels) {
        DocumentLibrary library;
        library.vesselId = vessel.id;
        library.name     = vessel.name;
        libraries->append(library);
    }
    return true;
}

bool DocumentLibraryScope::maySee(const QString& vesselId, bool* visible)
{
    m_errorString.clear();
    *visible = false;

    if (vesselId.isEmpty()) {
        *visible = true; // the Company library, everywhere
        return true;
    }

    QStringList ids;
    if (!visibleVesselIds(&ids)) {
        return false;
    }
    *visible = ids.contains(vesselId);
    return true;
}

bool DocumentLibraryScope::mayEdit(const QString& vesselId, bool* editable)
{
    m_errorString.clear();
    *editable = false;

    // Nothing invisible is editable. Checked first, so that "may I change
    // another vessel's library" is answered by the same code that decides
    // whether it exists as far as this installation is concerned.
    bool visible = false;
    if (!maySee(vesselId, &visible)) {
        return false;
    }
    if (!visible) {
        return true; // a successful "no"
    }

    const bool office = !m_installation.isConfigured()
                        || m_installation.mode() == InstallationMode::Office;
    if (office) {
        *editable = true; // the office edits everything it can see
        return true;
    }

    // On a ship: its own library only. The Company library is read-only here.
    *editable = !vesselId.isEmpty() && vesselId == m_installation.vesselScope();
    return true;
}

bool DocumentLibraryScope::mayEditStandardStructure() const
{
    return !m_installation.isConfigured()
           || m_installation.mode() == InstallationMode::Office;
}

QString DocumentLibraryScope::refusalFor(const QString& vesselId)
{
    if (vesselId.isEmpty()) {
        return QStringLiteral(
            "The Company library is managed at the office and cannot be changed here.");
    }
    return QStringLiteral("This vessel's library cannot be changed from this computer.");
}

QString DocumentLibraryScope::errorString() const
{
    return m_errorString;
}
