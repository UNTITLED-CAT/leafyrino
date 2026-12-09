// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "widgets/dialogs/ProfilesDialog.hpp"

#include "Application.hpp"
#include "controllers/profiles/ProfileController.hpp"
#include "controllers/profiles/ProfileSettings.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <vector>

namespace chatterino {

namespace {

QString displayName(const ProfileController::ProfileInfo &info)
{
    QString name = info.login.isEmpty() ? info.userID : info.login;
    if (info.active)
    {
        name += QStringLiteral("  (active)");
    }
    else if (!info.hasAccount)
    {
        name += QStringLiteral("  (account removed)");
    }
    else if (!info.hasData)
    {
        name += QStringLiteral("  (not used yet)");
    }
    return name;
}

QString loginOf(const QString &userID)
{
    for (const auto &info : getApp()->getProfiles()->profiles())
    {
        if (info.userID == userID)
        {
            return info.login.isEmpty() ? info.userID : info.login;
        }
    }
    return userID;
}

/// Asks which categories to use (and, if `targets` isn't empty, which
/// profile to write to). Returns false if the user cancelled.
bool pickCategories(QWidget *parent, const QString &title,
                    const QString &description,
                    const std::vector<ProfileController::ProfileInfo> &targets,
                    QString &target, QSet<profiles::Category> &selected)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    auto *layout = new QVBoxLayout(&dialog);

    auto *label = new QLabel(description);
    label->setWordWrap(true);
    layout->addWidget(label);

    QComboBox *targetCombo = nullptr;
    if (!targets.empty())
    {
        auto *form = new QFormLayout;
        targetCombo = new QComboBox;
        for (const auto &info : targets)
        {
            targetCombo->addItem(displayName(info), info.userID);
        }
        form->addRow(QStringLiteral("Copy into:"), targetCombo);
        layout->addLayout(form);
    }

    auto *group = new QGroupBox(QStringLiteral("What"));
    auto *groupLayout = new QVBoxLayout(group);
    std::vector<std::pair<profiles::Category, QCheckBox *>> boxes;
    for (const auto &cat : profiles::categories())
    {
        auto *box = new QCheckBox(cat.name);
        // Tabs replace the windows of the target, so they're opt-in
        box->setChecked(cat.category != profiles::Category::Tabs);
        groupLayout->addWidget(box);
        boxes.emplace_back(cat.category, box);
    }
    layout->addWidget(group);

    auto *selectButtons = new QHBoxLayout;
    auto *all = new QPushButton(QStringLiteral("All"));
    auto *none = new QPushButton(QStringLiteral("None"));
    selectButtons->addWidget(all);
    selectButtons->addWidget(none);
    selectButtons->addStretch(1);
    layout->addLayout(selectButtons);
    QObject::connect(all, &QPushButton::clicked, [&boxes] {
        for (auto &[cat, box] : boxes)
        {
            box->setChecked(true);
        }
    });
    QObject::connect(none, &QPushButton::clicked, [&boxes] {
        for (auto &[cat, box] : boxes)
        {
            box->setChecked(false);
        }
    });

    auto *warning = new QLabel(
        QStringLiteral("The selected parts of the target profile are "
                       "replaced. A backup of the settings files is made "
                       "before the first change."));
    warning->setWordWrap(true);
    layout->addWidget(warning);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok |
                                         QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
                     &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog,
                     &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted)
    {
        return false;
    }

    selected.clear();
    for (auto &[cat, box] : boxes)
    {
        if (box->isChecked())
        {
            selected.insert(cat);
        }
    }
    if (targetCombo != nullptr)
    {
        target = targetCombo->currentData().toString();
    }
    return !selected.isEmpty();
}

}  // namespace

ProfilesDialog::ProfilesDialog(QWidget *parent)
    : QDialog(parent)
    , list_(new QListWidget)
    , hint_(new QLabel)
    , copyButton_(new QPushButton(QStringLiteral("Copy to...")))
    , exportButton_(new QPushButton(QStringLiteral("Export...")))
    , importButton_(new QPushButton(QStringLiteral("Import...")))
    , deleteButton_(new QPushButton(QStringLiteral("Delete")))
{
    this->setAttribute(Qt::WA_DeleteOnClose);
    this->setWindowTitle(QStringLiteral("Leafyrino - Profiles"));
    this->resize(460, 360);

    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(QStringLiteral(
        "Every Twitch account has its own profile: windows, tabs, "
        "highlights, ignores, filters, nicknames, commands, moderation "
        "buttons, external tools, muted and logged channels, live "
        "notifications and user colors. Switch accounts to switch "
        "profiles."));
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto *row = new QHBoxLayout;
    row->addWidget(this->list_, 1);
    auto *buttons = new QVBoxLayout;
    buttons->addWidget(this->copyButton_);
    buttons->addWidget(this->exportButton_);
    buttons->addWidget(this->importButton_);
    buttons->addSpacing(12);
    buttons->addWidget(this->deleteButton_);
    buttons->addStretch(1);
    row->addLayout(buttons);
    layout->addLayout(row, 1);

    this->hint_->setWordWrap(true);
    layout->addWidget(this->hint_);

    auto *close = new QDialogButtonBox(QDialogButtonBox::Close);
    QObject::connect(close, &QDialogButtonBox::rejected, this,
                     &QDialog::close);
    layout->addWidget(close);

    QObject::connect(this->list_, &QListWidget::currentRowChanged, this,
                     [this] {
                         this->updateButtons();
                     });
    QObject::connect(this->copyButton_, &QPushButton::clicked, this, [this] {
        this->copyFromSelected();
    });
    QObject::connect(this->exportButton_, &QPushButton::clicked, this,
                     [this] {
                         this->exportSelected();
                     });
    QObject::connect(this->importButton_, &QPushButton::clicked, this,
                     [this] {
                         this->importIntoSelected();
                     });
    QObject::connect(this->deleteButton_, &QPushButton::clicked, this,
                     [this] {
                         this->deleteSelected();
                     });

    auto *profiles = getApp()->getProfiles();
    this->signalHolder_.managedConnect(profiles->profileChanged,
                                       [this](const auto &, const auto &) {
                                           this->refresh();
                                       });
    this->signalHolder_.managedConnect(profiles->profileUpdated,
                                       [this](const auto &) {
                                           this->refresh();
                                       });

    this->refresh();
}

void ProfilesDialog::showDialog(QWidget *parent)
{
    static QPointer<ProfilesDialog> instance;
    if (instance.isNull())
    {
        instance = new ProfilesDialog(parent);
    }
    instance->show();
    instance->raise();
    instance->activateWindow();
}

void ProfilesDialog::refresh()
{
    auto previous = this->selectedID();
    this->list_->clear();

    auto *profiles = getApp()->getProfiles();
    if (!profiles->isEnabled())
    {
        this->hint_->setText(
            QStringLiteral("Profiles are disabled in this mode."));
        this->updateButtons();
        return;
    }

    int select = -1;
    for (const auto &info : profiles->profiles())
    {
        auto *item = new QListWidgetItem(displayName(info));
        item->setData(Qt::UserRole, info.userID);
        item->setData(Qt::UserRole + 1, info.active);
        item->setData(Qt::UserRole + 2, info.hasAccount);
        this->list_->addItem(item);
        if (info.userID == previous || (previous.isEmpty() && info.active))
        {
            select = this->list_->count() - 1;
        }
    }
    if (select < 0 && this->list_->count() > 0)
    {
        select = 0;
    }
    this->list_->setCurrentRow(select);

    if (this->list_->count() == 0)
    {
        this->hint_->setText(
            QStringLiteral("Log in with a Twitch account to create a "
                           "profile."));
    }
    else
    {
        this->hint_->clear();
    }
    this->updateButtons();
}

QString ProfilesDialog::selectedID() const
{
    auto *item = this->list_->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString{};
}

void ProfilesDialog::updateButtons()
{
    auto *item = this->list_->currentItem();
    bool has = item != nullptr;
    bool active = has && item->data(Qt::UserRole + 1).toBool();
    bool hasAccount = has && item->data(Qt::UserRole + 2).toBool();

    this->copyButton_->setEnabled(has && this->list_->count() > 1);
    this->exportButton_->setEnabled(has);
    this->importButton_->setEnabled(has);
    this->deleteButton_->setEnabled(has && !active && !hasAccount);
}

void ProfilesDialog::copyFromSelected()
{
    auto *profiles = getApp()->getProfiles();
    auto from = this->selectedID();
    if (from.isEmpty())
    {
        return;
    }

    std::vector<ProfileController::ProfileInfo> targets;
    for (const auto &info : profiles->profiles())
    {
        if (info.userID != from)
        {
            targets.push_back(info);
        }
    }
    if (targets.empty())
    {
        return;
    }

    QString to;
    QSet<profiles::Category> selected;
    if (!pickCategories(
            this, QStringLiteral("Copy profile"),
            QStringLiteral("Copy parts of the profile \"%1\" into another "
                           "profile.")
                .arg(loginOf(from)),
            targets, to, selected))
    {
        return;
    }

    auto snapshot = profiles->readProfile(from);
    if (!snapshot)
    {
        QMessageBox::warning(this, QStringLiteral("Copy profile"),
                             snapshot.error());
        return;
    }
    auto res = profiles->writeProfile(to, *snapshot, selected);
    if (!res)
    {
        QMessageBox::warning(this, QStringLiteral("Copy profile"),
                             res.error());
        return;
    }
    this->hint_->setText(QStringLiteral("Copied from %1 to %2.")
                             .arg(loginOf(from), loginOf(to)));
}

void ProfilesDialog::exportSelected()
{
    auto *profiles = getApp()->getProfiles();
    auto id = this->selectedID();
    if (id.isEmpty())
    {
        return;
    }

    QString unused;
    QSet<profiles::Category> selected;
    if (!pickCategories(
            this, QStringLiteral("Export profile"),
            QStringLiteral("Export parts of the profile \"%1\". Account "
                           "tokens and other secrets are never exported.")
                .arg(loginOf(id)),
            {}, unused, selected))
    {
        return;
    }

    auto data = profiles->exportProfile(id, selected);
    if (!data)
    {
        QMessageBox::warning(this, QStringLiteral("Export profile"),
                             data.error());
        return;
    }

    auto suggested =
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
        QStringLiteral("/leafyrino-profile-%1.json").arg(loginOf(id));
    auto path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Export profile"), suggested,
        QStringLiteral("Leafyrino profile (*.json)"));
    if (path.isEmpty())
    {
        return;
    }

    QFile file(path);
    if (!file.open(QFile::WriteOnly | QFile::Truncate) ||
        file.write(*data) != data->size())
    {
        QMessageBox::warning(this, QStringLiteral("Export profile"),
                             QStringLiteral("Couldn't write %1: %2")
                                 .arg(path, file.errorString()));
        return;
    }
    this->hint_->setText(QStringLiteral("Exported to %1.").arg(path));
}

void ProfilesDialog::importIntoSelected()
{
    auto *profiles = getApp()->getProfiles();
    auto id = this->selectedID();
    if (id.isEmpty())
    {
        return;
    }

    auto path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Import profile"),
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        QStringLiteral("Leafyrino profile (*.json)"));
    if (path.isEmpty())
    {
        return;
    }

    QFile file(path);
    if (!file.open(QFile::ReadOnly))
    {
        QMessageBox::warning(this, QStringLiteral("Import profile"),
                             QStringLiteral("Couldn't read %1: %2")
                                 .arg(path, file.errorString()));
        return;
    }
    auto snapshot = ProfileController::parseExport(file.readAll());
    if (!snapshot)
    {
        QMessageBox::warning(this, QStringLiteral("Import profile"),
                             snapshot.error());
        return;
    }

    QString unused;
    QSet<profiles::Category> selected;
    if (!pickCategories(
            this, QStringLiteral("Import profile"),
            QStringLiteral("Import into the profile \"%1\". Parts missing "
                           "from the file are reset to the defaults.")
                .arg(loginOf(id)),
            {}, unused, selected))
    {
        return;
    }

    auto res = profiles->writeProfile(id, *snapshot, selected);
    if (!res)
    {
        QMessageBox::warning(this, QStringLiteral("Import profile"),
                             res.error());
        return;
    }
    this->hint_->setText(
        QStringLiteral("Imported into %1.").arg(loginOf(id)));
}

void ProfilesDialog::deleteSelected()
{
    auto *profiles = getApp()->getProfiles();
    auto id = this->selectedID();
    if (id.isEmpty())
    {
        return;
    }
    auto login = loginOf(id);
    if (QMessageBox::question(
            this, QStringLiteral("Delete profile"),
            QStringLiteral("Delete everything saved for \"%1\"? This can't be "
                           "undone.")
                .arg(login)) != QMessageBox::Yes)
    {
        return;
    }
    auto res = profiles->deleteProfile(id);
    if (!res)
    {
        QMessageBox::warning(this, QStringLiteral("Delete profile"),
                             res.error());
        return;
    }
    this->hint_->setText(QStringLiteral("Deleted %1.").arg(login));
}

}  // namespace chatterino
