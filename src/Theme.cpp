#include "Theme.h"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QSettings>
#include <QStyle>
#include <QStyleFactory>
#include <QSvgRenderer>
#include <QTimer>

using namespace Qt::StringLiterals;

namespace {

QString walColorsPath()
{
    return QDir::homePath() + u"/.cache/wal/colors.json"_s;
}

QColor mix(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t);
}

bool isDark(const QColor &c)
{
    return c.lightnessF() < 0.5;
}

// Testo leggibile sopra un colore pieno (es. la selezione).
QColor onColor(const QColor &c)
{
    // Luminanza relativa approssimata: i blu scuri vogliono il bianco anche se "medi".
    const qreal lum = 0.2126 * c.redF() + 0.7152 * c.greenF() + 0.0722 * c.blueF();
    return lum > 0.55 ? QColor(0x14, 0x16, 0x1a) : QColor(0xff, 0xff, 0xff);
}

// Tutta la palette nasce da tre colori: fondo dei documenti, testo, accento.
QPalette makePalette(const QColor &bg, const QColor &fg, const QColor &accent)
{
    const bool dark = isDark(bg);
    const QColor window = mix(bg, fg, dark ? 0.045 : 0.035);
    const QColor button = mix(bg, fg, dark ? 0.09 : 0.06);
    const QColor muted = mix(fg, bg, 0.42);
    const QColor disabled = mix(fg, bg, 0.6);
    // Il link deve leggersi sul fondo: sugli scuri l'accento si schiarisce.
    QColor link = accent;
    while (dark && link.lightnessF() < 0.68)
        link = link.lighter(115);
    while (!dark && link.lightnessF() > 0.45)
        link = link.darker(115);

    QPalette p;
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, fg);
    p.setColor(QPalette::Base, bg);
    p.setColor(QPalette::AlternateBase, mix(bg, fg, 0.03));
    p.setColor(QPalette::Text, fg);
    p.setColor(QPalette::Button, button);
    p.setColor(QPalette::ButtonText, fg);
    p.setColor(QPalette::BrightText, dark ? QColor(0xff, 0x8a, 0x80) : QColor(0xc6, 0x28, 0x28));
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, onColor(accent));
    p.setColor(QPalette::Accent, accent);
    p.setColor(QPalette::Link, link);
    p.setColor(QPalette::LinkVisited, link);
    p.setColor(QPalette::PlaceholderText, muted);
    p.setColor(QPalette::ToolTipBase, button);
    p.setColor(QPalette::ToolTipText, fg);
    // Ruoli dei rilievi di Fusion; Dark è anche lo sfondo attorno alle pagine dei PDF.
    p.setColor(QPalette::Light, mix(button, dark ? fg : QColor(Qt::white), 0.15));
    p.setColor(QPalette::Midlight, mix(button, fg, 0.08));
    p.setColor(QPalette::Mid, mix(bg, fg, 0.22));
    p.setColor(QPalette::Dark, dark ? bg.darker(135) : mix(bg, fg, 0.16));
    p.setColor(QPalette::Shadow, dark ? QColor(0, 0, 0) : mix(bg, fg, 0.4));

    for (auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, disabled);
    p.setColor(QPalette::Disabled, QPalette::Highlight, mix(accent, bg, 0.5));
    p.setColor(QPalette::Disabled, QPalette::Light, p.color(QPalette::Light));
    return p;
}

// Colori generati da pywal dallo sfondo del desktop.
bool loadPywal(QColor *bg, QColor *fg, QColor *accent)
{
    QFile f(walColorsPath());
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonObject special = root.value(u"special").toObject();
    const QJsonObject colors = root.value(u"colors").toObject();
    *bg = QColor(special.value(u"background").toString());
    *fg = QColor(special.value(u"foreground").toString());
    if (!bg->isValid() || !fg->isValid())
        return false;

    // Accento: il colore più saturo fra color1…color6, che si distingua dal fondo.
    *accent = QColor();
    qreal best = -1;
    for (int i = 1; i <= 6; ++i) {
        const QColor c(colors.value(u"color%1"_s.arg(i)).toString());
        if (!c.isValid() || qAbs(c.lightnessF() - bg->lightnessF()) < 0.12)
            continue;
        const qreal score = c.hslSaturationF() * (0.5 + qAbs(c.lightnessF() - bg->lightnessF()));
        if (score > best) {
            best = score;
            *accent = c;
        }
    }
    if (!accent->isValid())
        *accent = isDark(*bg) ? QColor(0x4c, 0x8d, 0xff) : QColor(0x2f, 0x6f, 0xdb);
    return true;
}

// Ogni icona Lucide è un SVG con stroke="currentColor": si ricolora sostituendo una parola.
QPixmap renderIcon(const QByteArray &svg, const QColor &color, int size, qreal scale)
{
    QByteArray data = svg;
    data.replace("currentColor", color.name().toLatin1());
    QSvgRenderer renderer(data);
    QPixmap pm(QSize(size, size) * scale);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    renderer.render(&p);
    p.end();
    pm.setDevicePixelRatio(scale);
    return pm;
}

QHash<QString, QIcon> &iconCache()
{
    static QHash<QString, QIcon> cache;
    return cache;
}

} // namespace

Theme *Theme::instance()
{
    static Theme *theme = new Theme(qApp);
    return theme;
}

Theme::Theme(QObject *parent)
    : QObject(parent)
{
}

bool Theme::pywalAvailable()
{
    return QFile::exists(walColorsPath());
}

void Theme::init()
{
    // Fusion su tutte le piattaforme: è lo stile che risponde meglio a palette e foglio di stile.
    QApplication::setStyle(QStyleFactory::create(u"Fusion"_s));
    m_systemPalette = QApplication::style()->standardPalette();

    const QString saved = QSettings().value("appearance/theme").toString();
    if (saved == u"dark")
        m_mode = Mode::Dark;
    else if (saved == u"light")
        m_mode = Mode::Light;
    else if (saved == u"system")
        m_mode = Mode::System;
    else
        m_mode = pywalAvailable() ? Mode::Pywal : Mode::System;

    // pywal riscrive colors.json quando cambia lo sfondo: l'app lo segue dal vivo.
    if (pywalAvailable())
        m_walWatcher.addPath(walColorsPath());
    auto *debounce = new QTimer(this);
    debounce->setSingleShot(true);
    debounce->setInterval(200);
    connect(&m_walWatcher, &QFileSystemWatcher::fileChanged, this, [this, debounce] {
        if (!m_walWatcher.files().contains(walColorsPath()) && pywalAvailable())
            m_walWatcher.addPath(walColorsPath());
        debounce->start();
    });
    connect(debounce, &QTimer::timeout, this, [this] {
        if (m_mode == Mode::Pywal)
            apply();
    });

    apply();
}

void Theme::setMode(Mode mode)
{
    m_mode = mode;
    static const char *names[] = {"pywal", "dark", "light", "system"};
    QSettings().setValue("appearance/theme", QString::fromLatin1(names[int(mode)]));
    apply();
}

void Theme::apply()
{
    QColor bg, fg, accent;
    bool styled = true;
    switch (m_mode) {
    case Mode::Pywal:
        if (loadPywal(&bg, &fg, &accent))
            break;
        [[fallthrough]];   // colors.json sparito o illeggibile: il tema scuro è il più vicino
    case Mode::Dark:
        bg = QColor(0x17, 0x19, 0x1e);
        fg = QColor(0xdd, 0xe1, 0xe6);
        accent = QColor(0x4c, 0x8d, 0xff);
        break;
    case Mode::Light:
        bg = QColor(0xff, 0xff, 0xff);
        fg = QColor(0x1f, 0x23, 0x28);
        accent = QColor(0x2f, 0x6f, 0xdb);
        break;
    case Mode::System:
        styled = false;
        break;
    }

    const QPalette palette = styled ? makePalette(bg, fg, accent) : m_systemPalette;
    QApplication::setPalette(palette);
    qApp->setStyleSheet(styled ? styleSheet(palette) : QString());

    iconCache().clear();
    for (auto &[action, name] : m_actions)
        if (action)
            action->setIcon(icon(name));
    for (auto &[button, name] : m_buttons)
        if (button)
            button->setIcon(icon(name));
    emit changed();
}

QIcon Theme::icon(const QString &name) const
{
    auto it = iconCache().constFind(name);
    if (it != iconCache().cend())
        return *it;

    QFile f(u":/lucide/"_s + name + u".svg"_s);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    const QByteArray svg = f.readAll();

    const QPalette p = QApplication::palette();
    // Le icone un filo più tenui del testo: la barra resta calma, il contenuto in primo piano.
    const QColor normal = mix(p.color(QPalette::WindowText), p.color(QPalette::Window), 0.12);
    const QColor active = p.color(QPalette::WindowText);
    const QColor disabled = p.color(QPalette::Disabled, QPalette::WindowText);
    const QColor selected = p.color(QPalette::HighlightedText);

    QIcon icon;
    for (int size : {16, 18, 20, 24, 32, 48}) {
        for (qreal scale : {1.0, 2.0}) {
            icon.addPixmap(renderIcon(svg, normal, size, scale), QIcon::Normal);
            icon.addPixmap(renderIcon(svg, active, size, scale), QIcon::Active);
            icon.addPixmap(renderIcon(svg, disabled, size, scale), QIcon::Disabled);
            icon.addPixmap(renderIcon(svg, selected, size, scale), QIcon::Selected);
        }
    }
    iconCache().insert(name, icon);
    return icon;
}

void Theme::setIcon(QAction *action, const QString &name)
{
    action->setIcon(icon(name));
    m_actions.append({action, name});
}

void Theme::setIcon(QAbstractButton *button, const QString &name)
{
    button->setIcon(icon(name));
    m_buttons.append({button, name});
}

QString Theme::styleSheet(const QPalette &p)
{
    const QColor window = p.color(QPalette::Window);
    const QColor base = p.color(QPalette::Base);
    const QColor fg = p.color(QPalette::WindowText);
    const QColor accent = p.color(QPalette::Highlight);
    const bool dark = isDark(window);
    const QColor border = mix(window, fg, dark ? 0.12 : 0.13);
    const QColor hover = mix(window, fg, dark ? 0.08 : 0.06);
    const QColor pressed = mix(window, fg, dark ? 0.14 : 0.11);
    const QColor muted = p.color(QPalette::PlaceholderText);
    const QColor selectedSoft = mix(base, accent, dark ? 0.35 : 0.18);
    const QColor handle = mix(window, fg, dark ? 0.22 : 0.25);
    const QColor handleHover = mix(window, fg, dark ? 0.35 : 0.4);

    // Le × delle schede e del pannello: immagini nei colori del tema.
    const QString closePath = m_assets.filePath(u"close.png"_s);
    const QString closeHoverPath = m_assets.filePath(u"close-hover.png"_s);
    QFile x(u":/lucide/x.svg"_s);
    if (m_assets.isValid() && x.open(QIODevice::ReadOnly)) {
        const QByteArray svg = x.readAll();
        renderIcon(svg, muted, 16, 2.0).save(closePath);
        renderIcon(svg, fg, 16, 2.0).save(closeHoverPath);
    }

    auto c = [](const QColor &col) { return col.name(); };
    QString qss = uR"(
QMainWindow, QMainWindow::separator { background: @window; }
QMainWindow::separator { width: 1px; height: 1px; background: @border; }

QMenuBar { background: @window; padding: 2px 4px; }
QMenuBar::item { background: transparent; padding: 4px 9px; border-radius: 5px; }
QMenuBar::item:selected { background: @hover; }
QMenu { background: @base; border: 1px solid @border; padding: 5px; }
QMenu::item { padding: 6px 28px 6px 10px; border-radius: 5px; }
QMenu::item:selected { background: @selsoft; color: @fg; }
QMenu::item:disabled { color: @muted; }
QMenu::separator { height: 1px; background: @border; margin: 5px 8px; }
QMenu::icon { padding-left: 8px; }

QToolBar { background: @window; border: none; spacing: 2px; }
QToolBar#mainToolBar { border-bottom: 1px solid @border; padding: 4px 8px; }
QToolBar#findBar { border-top: 1px solid @border; padding: 5px 8px; }
QToolBar::separator { background: @border; width: 1px; margin: 7px 6px; }
QToolBar QToolButton { background: transparent; border: none; border-radius: 6px; padding: 5px; }
QToolBar QToolButton:hover { background: @hover; }
QToolBar QToolButton:pressed { background: @pressed; }
QToolBar QToolButton:checked { background: @selsoft; }
QToolBar QLabel { color: @muted; padding: 0 4px; }

QTabWidget::pane { border: none; background: @base; }
QTabBar { background: @window; }
QTabBar::tab { background: transparent; color: @muted; padding: 7px 10px 7px 14px; margin: 4px 0 0 4px;
               border: none; border-bottom: 2px solid transparent; border-top-left-radius: 6px; border-top-right-radius: 6px; }
QTabBar::tab:hover:!selected { color: @fg; background: @hover; }
QTabBar::tab:selected { color: @fg; background: @base; border-bottom: 2px solid @accent; }
QTabBar::close-button { image: url(@close); subcontrol-position: right; margin-left: 4px; border-radius: 4px; }
QTabBar::close-button:hover { image: url(@closehover); background: @pressed; }
QTabBar::scroller { width: 22px; }

QDockWidget { titlebar-close-icon: url(@close); titlebar-normal-icon: url(@close); }
QDockWidget::title { background: @window; padding: 8px 10px; text-align: left; border-bottom: 1px solid @border; }
QDockWidget::close-button, QDockWidget::float-button { border: none; border-radius: 4px; padding: 2px; background: transparent; }
QDockWidget::close-button:hover { background: @hover; }
QTreeView { background: @window; border: none; outline: 0; show-decoration-selected: 0; }
QTreeView::item { padding: 4px 2px; border-radius: 5px; }
QTreeView::item:hover { background: @hover; }
QTreeView::item:selected { background: @selsoft; color: @fg; }

QStatusBar { background: @window; border-top: 1px solid @border; color: @muted; }
QStatusBar QLabel { color: @muted; padding: 1px 6px; }
QStatusBar::item { border: none; }

QLineEdit { background: @base; border: 1px solid @border; border-radius: 6px; padding: 5px 8px;
            selection-background-color: @accent; selection-color: @onaccent; }
QLineEdit:focus { border: 1px solid @accent; }

QPushButton { background: @button; color: @fg; border: 1px solid @border; border-radius: 6px; padding: 6px 14px; }
QPushButton:hover { background: @hover; }
QPushButton:pressed { background: @pressed; }
QPushButton:default { background: @accent; color: @onaccent; border: 1px solid @accent; }
QPushButton:default:hover { background: @accenthover; }
QPushButton:flat { background: transparent; border: none; color: @muted; }
QPushButton:flat:hover { color: @fg; background: @hover; }

QListView { background: transparent; border: none; outline: 0; }
QPlainTextEdit { background: @base; border: none; border-top: 1px solid @border; }

QToolTip { background: @button; color: @fg; border: 1px solid @border; padding: 4px 7px; border-radius: 5px; }

QScrollBar:vertical { background: transparent; width: 12px; margin: 0; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 0; }
QScrollBar::handle:vertical { background: @handle; border-radius: 3px; min-height: 36px; margin: 3px 3px; }
QScrollBar::handle:horizontal { background: @handle; border-radius: 3px; min-width: 36px; margin: 3px 3px; }
QScrollBar::handle:hover { background: @handlehover; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
)"_s;

    // Prima i nomi più lunghi: @closehover contiene @close.
    const QList<QPair<QString, QString>> vars = {
        {u"@closehover"_s, closeHoverPath}, {u"@close"_s, closePath},
        {u"@accenthover"_s, c(dark ? accent.lighter(115) : accent.darker(110))},
        {u"@onaccent"_s, c(p.color(QPalette::HighlightedText))},
        {u"@handlehover"_s, c(handleHover)}, {u"@handle"_s, c(handle)},
        {u"@selsoft"_s, c(selectedSoft)}, {u"@pressed"_s, c(pressed)}, {u"@hover"_s, c(hover)},
        {u"@window"_s, c(window)}, {u"@base"_s, c(base)}, {u"@button"_s, c(p.color(QPalette::Button))},
        {u"@border"_s, c(border)}, {u"@muted"_s, c(muted)}, {u"@accent"_s, c(accent)}, {u"@fg"_s, c(fg)},
    };
    for (const auto &[key, value] : vars)
        qss.replace(key, value);
    return qss;
}
