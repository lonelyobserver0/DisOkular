#pragma once

#include <QFileSystemWatcher>
#include <QIcon>
#include <QObject>
#include <QPalette>
#include <QPointer>
#include <QTemporaryDir>

class QAbstractButton;
class QAction;

// Aspetto dell'applicazione: palette, foglio di stile e icone incluse (Lucide).
// Le icone non dipendono dal tema di icone del sistema, che su Hyprland spesso manca.
class Theme : public QObject
{
    Q_OBJECT

public:
    enum class Mode { Pywal, Dark, Light, System };

    static Theme *instance();

    // Da chiamare dopo aver creato QApplication: applica il tema salvato.
    void init();

    Mode mode() const { return m_mode; }
    void setMode(Mode mode);
    // I colori del desktop generati da pywal (~/.cache/wal/colors.json) esistono?
    static bool pywalAvailable();

    // Icona del set incluso nei colori del tema corrente.
    QIcon icon(const QString &name) const;
    // Come icon(), ma l'icona viene ricolorata da sola quando il tema cambia.
    void setIcon(QAction *action, const QString &name);
    void setIcon(QAbstractButton *button, const QString &name);

signals:
    void changed();

private:
    explicit Theme(QObject *parent = nullptr);
    void apply();
    QString styleSheet(const QPalette &p);

    Mode m_mode = Mode::System;
    QPalette m_systemPalette;
    QFileSystemWatcher m_walWatcher;
    QTemporaryDir m_assets;   // immagini per il foglio di stile (es. la × delle schede)
    QList<QPair<QPointer<QAction>, QString>> m_actions;
    QList<QPair<QPointer<QAbstractButton>, QString>> m_buttons;
};
