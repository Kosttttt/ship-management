#include "modules/documents/ui/DocumentTrailLabel.h"

#include <QFont>

namespace {

// The one separator. A page read "Company > Deck" while the overview read
// "Company › Deck" for exactly as long as each view had its own copy.
const QString kBetween = QStringLiteral(" › ");

} // namespace

DocumentTrailLabel::DocumentTrailLabel(const QString& objectName, bool bold, QWidget* parent)
    : QLabel(QString(), parent)
{
    setObjectName(objectName);
    setWordWrap(true);

    if (bold) {
        QFont crumbFont = font();
        crumbFont.setBold(true);
        setFont(crumbFont);
    } else {
        setEnabled(false); // renders as secondary text
    }
}

void DocumentTrailLabel::setTrail(const QStringList& trail)
{
    setText(trail.join(kBetween));
}
