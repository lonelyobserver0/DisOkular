#include "Language.h"
#include "MainWindow.h"
#include "MarkdownView.h"
#include "SingleInstance.h"
#include "Theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QIcon>
#include <QJsonArray>
#include <QProcess>

static QString absolute(const QString &path)
{
    return QFileInfo(path).absoluteFilePath();
}

int main(int argc, char *argv[])
{
    MarkdownView::registerUrlScheme();
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("DisOkular"));
    QApplication::setOrganizationName(QStringLiteral("LoneObs"));
    QApplication::setApplicationVersion(QStringLiteral("0.1"));
    // Su Wayland diventa l'app_id: il compositore trova così disokular.desktop e la sua icona.
    QGuiApplication::setDesktopFileName(QStringLiteral("disokular"));
    // Prima di qualsiasi testo, compreso l'aiuto della riga di comando.
    Language::install();
    Theme::instance()->init();
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("disokular"), QIcon(QStringLiteral(":/icons/disokular.svg"))));

    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate("main",
        "Lettore di documenti PDF, Markdown e LaTeX.\n\n"
        "Ricerca in avanti SyncTeX (dall'editor al PDF):\n"
        "  disokular --forward RIGA[:COLONNA] sorgente.tex [principale.tex|.pdf]"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption forward(QStringLiteral("forward"),
                               QCoreApplication::translate("main", "Mostra nel PDF la riga RIGA[:COLONNA] del primo file."),
                               QCoreApplication::translate("main", "riga[:colonna]"));
    QCommandLineOption newInstance(QStringLiteral("new-instance"),
                                   QCoreApplication::translate("main", "Apri una finestra nuova invece di usare quella già aperta."));
    parser.addOption(forward);
    parser.addOption(newInstance);
    parser.addPositionalArgument(QStringLiteral("file"), QCoreApplication::translate("main", "Documenti da aprire"), QStringLiteral("[file...]"));
    parser.process(app);

    // I percorsi vanno resi assoluti qui: l'istanza che li riceve ha un'altra cartella corrente.
    const QStringList files = parser.positionalArguments();
    QJsonObject request;
    if (parser.isSet(forward)) {
        const QStringList pos = parser.value(forward).split(u':');
        bool ok = false;
        const int line = pos.value(0).toInt(&ok);
        if (!ok || line < 1 || files.isEmpty())
            parser.showHelp(1);
        request[QStringLiteral("forward")] = QJsonObject{
            {QStringLiteral("file"), absolute(files.at(0))},
            {QStringLiteral("line"), line},
            {QStringLiteral("column"), pos.value(1).toInt()},
            {QStringLiteral("main"), files.size() > 1 ? absolute(files.at(1)) : QString()},
        };
    } else {
        QJsonArray open;
        for (const QString &f : files)
            open.append(absolute(f));
        request[QStringLiteral("open")] = open;
    }

    if (!parser.isSet(newInstance) && SingleInstance::sendToRunning(request))
        return 0;

    MainWindow w;
    SingleInstance instance;
    if (!parser.isSet(newInstance)) {
        instance.listen();
        QObject::connect(&instance, &SingleInstance::requestReceived, &w, &MainWindow::handleRequest);
    }
    w.show();
    w.handleRequest(request);

    const int rc = app.exec();

    // Cambio di lingua: si riparte con gli stessi documenti. Il socket va liberato prima,
    // altrimenti la nuova istanza consegnerebbe i file a questa, che sta chiudendo.
    if (w.restartRequested()) {
        instance.close();
        QProcess::startDetached(QApplication::applicationFilePath(), w.openFiles());
    }
    return rc;
}
