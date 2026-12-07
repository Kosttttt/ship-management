#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QTextStream>

// **Core has no screens** (CLAUDE.md §4, step4-followups-spec.md §1).
//
// Step 4 put a 261-line widget into `src/core/` as a header-only file,
// because ShipCore links Qt6::Core and Qt6::Sql and the shell and the modules
// had no shared screen library. It compiled, it worked, and nothing in the
// build said it was wrong — which is why §1 asks for this test along with the
// new ShipWidgets library.
//
// It reads the source files rather than compiling anything: a widget header
// included from core would only break the build if ShipCore itself compiled
// it, and the whole trick was that it did not. So the rule is checked as what
// it is — a rule about what is written in `src/core/`.
class TestCoreHasNoWidgets : public QObject
{
    Q_OBJECT

private slots:
    void noWidgetIncludes();
};

namespace {

// Every file in src/core/, which is a flat folder.
QStringList coreSources()
{
    const QDir core(QStringLiteral(SHIP_CORE_DIR));
    return core.entryList({QStringLiteral("*.h"), QStringLiteral("*.cpp")}, QDir::Files,
                          QDir::Name);
}

} // namespace

void TestCoreHasNoWidgets::noWidgetIncludes()
{
    const QStringList files = coreSources();

    // A folder that reads as empty would make this test pass by accident,
    // which is the one failure a rule-checking test must not have.
    QVERIFY2(files.size() > 10,
             qPrintable(QStringLiteral("src/core/ read as %1 files — wrong path?")
                            .arg(files.size())));

    // Any Qt Widgets header: the module include <QtWidgets>, a class header
    // such as <QWidget> or <QPushButton>, or the long form
    // <QtWidgets/QWidget>. Matched on the include line so that the word
    // "widget" in a comment is not a failure.
    //
    // The list of class names is deliberately not exhaustive — it is the set
    // that would plausibly be reached for. <QtWidgets/...> and the module
    // header catch the rest.
    const QRegularExpression widgetInclude(
        QStringLiteral(R"(^\s*#\s*include\s*[<"](QtWidgets|QtWidgets/|QWidget|QDialog|QLabel|)"
                       R"(QPushButton|QLineEdit|QListWidget|QTableWidget|QTreeWidget|QComboBox|)"
                       R"(QMessageBox|QInputDialog|QFileDialog|QLayout|QHBoxLayout|QVBoxLayout|)"
                       R"(QFormLayout|QGridLayout|QMainWindow|QApplication|QAbstractItemModel))"));

    QStringList offenders;
    for (const QString& name : files) {
        QFile file(QDir(QStringLiteral(SHIP_CORE_DIR)).filePath(name));
        QVERIFY2(file.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(name));

        QTextStream in(&file);
        int         lineNumber = 0;
        while (!in.atEnd()) {
            const QString line = in.readLine();
            ++lineNumber;
            if (widgetInclude.match(line).hasMatch()) {
                offenders.append(QStringLiteral("%1:%2: %3").arg(name).arg(lineNumber).arg(line));
            }
        }
    }

    QVERIFY2(offenders.isEmpty(),
             qPrintable(QStringLiteral("src/core/ must contain no screens — move the widget to "
                                       "src/widgets/ (ShipWidgets):\n%1")
                            .arg(offenders.join(QStringLiteral("\n")))));
}

QTEST_MAIN(TestCoreHasNoWidgets)
#include "tst_CoreHasNoWidgets.moc"
