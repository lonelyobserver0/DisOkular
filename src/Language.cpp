#include "Language.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

using namespace Qt::StringLiterals;

namespace Language {

Choice saved()
{
    const QString value = QSettings().value("appearance/language").toString();
    if (value == u"it")
        return Choice::Italian;
    if (value == u"en")
        return Choice::English;
    return Choice::Automatic;
}

void save(Choice choice)
{
    QSettings s;
    switch (choice) {
    case Choice::Automatic: s.remove("appearance/language"); break;
    case Choice::Italian:   s.setValue("appearance/language", u"it"_s); break;
    case Choice::English:   s.setValue("appearance/language", u"en"_s); break;
    }
}

QString code(Choice choice)
{
    switch (choice) {
    case Choice::Italian: return u"it"_s;
    case Choice::English: return u"en"_s;
    case Choice::Automatic: break;
    }
    // uiLanguages() è in ordine di preferenza ("it-IT", "en-US", "en"…): vince la prima nota.
    for (const QString &lang : QLocale::system().uiLanguages()) {
        if (lang.startsWith(u"it"))
            return u"it"_s;
        if (lang.startsWith(u"en"))
            return u"en"_s;
    }
    return u"en"_s;
}

void install()
{
    const QString lang = code(saved());
    QLocale::setDefault(QLocale(lang == u"it" ? QLocale::Italian : QLocale::English,
                                lang == u"it" ? QLocale::Italy : QLocale::UnitedStates));

    if (lang == u"en") {
        // Testi dell'app: l'italiano è la lingua del sorgente, l'inglese la traduzione.
        auto *app = new QTranslator(qApp);
        if (app->load(u":/i18n/disokular_en.qm"_s))
            QCoreApplication::installTranslator(app);
    } else {
        // I testi di Qt (Sì/No dei dialoghi, selettore dei file) sono in inglese di partenza:
        // in italiano serve la loro traduzione.
        auto *qt = new QTranslator(qApp);
        if (qt->load(QLocale(QLocale::Italian), u"qtbase"_s, u"_"_s, QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
            QCoreApplication::installTranslator(qt);
    }
}

} // namespace Language
