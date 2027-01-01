#include "SettingsPage.h"

#include "app/Services.h"
#include "settings/Sections.h"
#include "settings/SettingsKit.h"
#include "widgets/Icon.h"
#include "widgets/Motion.h"
#include "widgets/NavItem.h"
#include "widgets/Text.h"

#include <QAbstractButton>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QPushButton>
#include <QUrl>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QPainter>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {

// The sub-navigation column with its hairline on the right.
#ifdef Q_OS_WIN
QWidget* xboxAccountPage(const QString& settingsFile)
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->addWidget(new Label(QStringLiteral("Xbox account"), Label::Style::Title));
    auto* note = new Label(QStringLiteral("Manage your Microsoft account and Xbox library using official services. "
        "In-launcher authentication and console game installation are not available yet."), Label::Style::Caption);
    note->setWordWrap(true);
    layout->addWidget(note);
    const auto addLink = [page, layout](const QString& caption, const QString& url) {
        auto* button = new QPushButton(caption, page);
        QObject::connect(button, &QPushButton::clicked, page, [page, url] {
            if (!QDesktopServices::openUrl(QUrl(url)))
                page->setToolTip(QStringLiteral("Could not open the official service."));
        });
        layout->addWidget(button);
    };
    addLink(QStringLiteral("Manage Microsoft account"), QStringLiteral("https://account.microsoft.com/"));
    addLink(QStringLiteral("Open Xbox profile"), QStringLiteral("https://www.xbox.com/"));
    addLink(QStringLiteral("Open official PC game library"), QStringLiteral("ms-xbox:"));
    addLink(QStringLiteral("Open Xbox Cloud Gaming"), QStringLiteral("https://www.xbox.com/play"));
    layout->addWidget(new Label(QStringLiteral("External Xbox engines"), Label::Style::Title));
    auto* engineNote = new Label(QStringLiteral("Launch a trusted, separately installed engine. "
        "These experimental projects do not provide Xbox Live or cloud access through an emulated console."), Label::Style::Caption);
    engineNote->setWordWrap(true);
    layout->addWidget(engineNote);
    const auto addEngine = [page, layout, settingsFile](const QString& caption, const QString& executable, bool acceptsTitle) {
        const auto key = QStringLiteral("externalEngines/") + executable;
        auto* status = new Label({}, Label::Style::Caption);
        status->setWordWrap(true);
        layout->addWidget(status);
        auto* controls = new QHBoxLayout;
        auto* launch = new QPushButton(caption, page);
        auto* browse = new QPushButton(QStringLiteral("Configure"), page);
        auto* clear = new QPushButton(QStringLiteral("Forget path"), page);
        controls->addWidget(launch);
        controls->addWidget(browse);
        controls->addWidget(clear);
        auto* openTitle = new QPushButton(QStringLiteral("Open game"), page);
        if (acceptsTitle)
            controls->addWidget(openTitle);
        else
            openTitle->hide();
        layout->addLayout(controls);
        const auto valid = [](const QString& path) {
            const QFileInfo file(path);
            return file.isFile() && file.suffix().compare(QStringLiteral("exe"), Qt::CaseInsensitive) == 0;
        };
        const auto resolve = [settingsFile, key, executable, valid] {
            QSettings settings(settingsFile, QSettings::IniFormat);
            const auto saved = settings.value(key).toString();
            if (!saved.isEmpty())
                return valid(saved) ? saved : QString{};
            return QStandardPaths::findExecutable(executable);
        };
        const auto refresh = [status, launch, openTitle, resolve] {
            const auto path = resolve();
            status->setText(path.isEmpty() ? QStringLiteral("Not configured") : path);
            launch->setEnabled(!path.isEmpty());
            openTitle->setEnabled(!path.isEmpty());
        };
        QObject::connect(browse, &QPushButton::clicked, page, [page, settingsFile, key, valid, resolve, refresh] {
            const auto path = QFileDialog::getOpenFileName(page, QStringLiteral("Select trusted engine executable"),
                resolve(), QStringLiteral("Windows executable (*.exe)"));
            if (!valid(path))
                return;
            QSettings settings(settingsFile, QSettings::IniFormat);
            settings.setValue(key, QFileInfo(path).absoluteFilePath());
            settings.sync();
            refresh();
        });
        QObject::connect(clear, &QPushButton::clicked, page, [settingsFile, key, refresh] {
            QSettings settings(settingsFile, QSettings::IniFormat);
            settings.remove(key);
            settings.sync();
            refresh();
        });
        QObject::connect(launch, &QPushButton::clicked, page, [page, resolve, refresh] {
            const QFileInfo file(resolve());
            if (!file.isFile() || !QProcess::startDetached(file.absoluteFilePath(), QStringList{}, file.absolutePath()))
                QMessageBox::warning(page, QStringLiteral("Engine launch failed"), QStringLiteral("Check the configured executable."));
            refresh();
        });
        QObject::connect(openTitle, &QPushButton::clicked, page, [page, resolve, refresh] {
            const auto title = QFileDialog::getExistingDirectory(page, QStringLiteral("Select trusted unpacked Xbox game folder"));
            if (title.isEmpty())
                return;
            if (!QFileInfo::exists(title + QStringLiteral("/MicrosoftGame.config")) &&
                !QFileInfo::exists(title + QStringLiteral("/AppxManifest.xml"))) {
                QMessageBox::warning(page, QStringLiteral("Game folder not recognized"), QStringLiteral("Select a folder containing MicrosoftGame.config or AppxManifest.xml."));
                return;
            }
            if (QMessageBox::question(page, QStringLiteral("Launch external game"), QStringLiteral("XValkyrie executes title code without a sandbox. Only continue with trusted, authorized game files.")) != QMessageBox::Yes)
                return;
            const QFileInfo file(resolve());
            if (!file.isFile() || !QProcess::startDetached(file.absoluteFilePath(), QStringList{title}, file.absolutePath()))
                QMessageBox::warning(page, QStringLiteral("Engine launch failed"), QStringLiteral("Check the configured executable."));
            refresh();
        });
        refresh();
    };
    addLink(QStringLiteral("Get xone-native"), QStringLiteral("https://github.com/fabegalo/xone-native/releases"));
    addEngine(QStringLiteral("Launch xone-native dashboard tool"), QStringLiteral("xone-launcher.exe"), false);
    addLink(QStringLiteral("Get XValkyrie"), QStringLiteral("https://github.com/sammwyy/xvalkyrie"));
    addEngine(QStringLiteral("Launch XValkyrie"), QStringLiteral("xvalkyrie.exe"), true);
    layout->addStretch();
    return page;
}
#endif

class SubNav : public QWidget {
public:
    SubNav()
    {
        setFixedWidth(220);
        connect(&Theme::instance(), &Theme::changed, this, qOverload<>(&QWidget::update));
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(QRect(width() - 1, 0, 1, height()), Theme::color(Theme::Role::Divider));
    }
};

}

SettingsPage::SettingsPage(Services& services, QWidget* parent)
    : QWidget(parent)
    , m_stack(new QStackedWidget)
{
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    auto* nav = new SubNav;
    auto* nv = new QVBoxLayout(nav);
    nv->setContentsMargins(12, Metrics::S12 - 4, 13, 16);
    nv->setSpacing(2);
    auto* navTitle = new Label(QStringLiteral("Settings"), Label::Style::Title);
    navTitle->setContentsMargins(8, 0, 0, 10);
    nv->addWidget(navTitle);
    auto* group = new QButtonGroup(this);
    // the sections in Section order, then how the column groups them
    QStringList names = {QStringLiteral("Console"), QStringLiteral("Network"), QStringLiteral("Shaders"), QStringLiteral("Run profile"),
                         QStringLiteral("Overlay"), QStringLiteral("Game folders"), QStringLiteral("Input"), QStringLiteral("Graphics"),
                         QStringLiteral("Logs & crash reports"), QStringLiteral("Updates"), QStringLiteral("About"),
                         QStringLiteral("Saves")};
#ifdef Q_OS_LINUX
    names << QStringLiteral("Linux");
#endif
#ifdef Q_OS_WIN
    names << QStringLiteral("Xbox account");
#endif
    for (int i = 0; i < names.size(); ++i) {
        auto* item = new NavItem(names[i], SettingsKit::sectionIcon(names[i]));
        item->setTextSize(13);
        group->addButton(item, i);
        m_nav << item;
        m_names << names[i];
        connect(item, &QAbstractButton::clicked, this, [this, i] { showSection(Section(i)); });
    }
    const QList<QPair<QString, QList<Section>>> groups = {
        {QStringLiteral("Play"), {Section::Console, Section::Graphics, Section::Input, Section::Overlay}},
#ifdef Q_OS_LINUX
        {QStringLiteral("Emulation"), {Section::Shaders, Section::RunProfile, Section::Network, Section::Linux}},
#else
        {QStringLiteral("Emulation"), {Section::Shaders, Section::RunProfile, Section::Network}},
#endif
#ifdef Q_OS_WIN
        {QStringLiteral("Account"), {Section::XboxAccount}},
#endif
        {QStringLiteral("Launcher"), {Section::GameFolders, Section::Saves, Section::Logs, Section::Updates, Section::About}},
    };
    for (const auto& [caption, sections] : groups) {
        auto* label = new Label(caption, Label::Style::Caption, Theme::Role::Text3);
        label->setContentsMargins(8, nv->count() > 1 ? 14 : 0, 0, 4);
        nv->addWidget(label);
        for (Section sec : sections)
            nv->addWidget(m_nav[int(sec)]);
    }
    new NavHighlight(group, nav);
    nv->addStretch(1);
    auto* footer = new Label(QStringLiteral("Changes save as you make them. Console and graphics changes apply on the next launch."),
                             Label::Style::Caption, Theme::Role::Text3);
    footer->setWordWrap(true);
    footer->setContentsMargins(10, 0, 10, 4);
    nv->addWidget(footer);
    row->addWidget(nav);

    QList<QWidget*> pages = {
        SettingsSections::console(services), SettingsSections::network(services), SettingsSections::shaders(services),
        SettingsSections::runProfile(services), SettingsSections::overlay(services), SettingsSections::gameFolders(services, [this] { emit addGamesRequested(); }),
        SettingsSections::input(services), SettingsSections::graphics(services), SettingsSections::logs(services),
        SettingsSections::updates(services), SettingsSections::about(services), SettingsSections::saves(services),
    };
#ifdef Q_OS_LINUX
    pages << SettingsSections::linuxCompat(services);
#endif
#ifdef Q_OS_WIN
    pages << xboxAccountPage(services.settings.fileName());
#endif
    for (QWidget* page : pages) {
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        page->setObjectName(QStringLiteral("scrollContents"));
        scroll->setWidget(page);
        m_stack->addWidget(scroll);
    }
    row->addWidget(m_stack, 1);
    showSection(Section::Console);
}

void SettingsPage::showSection(Section section)
{
    m_nav[int(section)]->setChecked(true);
    Motion::switchTo(m_stack, m_stack->widget(int(section)));
}

QWidget* SettingsPage::sectionPage(Section section) const
{
    return static_cast<QScrollArea*>(m_stack->widget(int(section)))->widget();
}
