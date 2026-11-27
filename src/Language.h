#pragma once

#include <QString>

// Lingua dell'interfaccia. I testi del codice sono in italiano; l'inglese è una traduzione
// Qt (i18n/disokular_en.ts) inclusa nell'eseguibile.
namespace Language {

enum class Choice { Automatic, Italian, English };

Choice saved();
void save(Choice choice);

// "it" o "en". Automatica: la prima fra italiano e inglese nelle lingue del sistema;
// se il sistema non ne preferisce nessuna delle due, inglese.
QString code(Choice choice);

// Da chiamare subito dopo aver creato QApplication, prima di costruire qualsiasi testo.
void install();

} // namespace Language
