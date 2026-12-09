// SPDX-FileCopyrightText: 2026 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#pragma once

#include <pajlada/signals/signalholder.hpp>
#include <QDialog>
#include <QString>

class QListWidget;
class QPushButton;
class QLabel;

namespace chatterino {

/// Lists all profiles (one per Twitch account) and lets the user copy parts
/// of one profile into another, export and import profiles and delete the
/// data of removed accounts.
class ProfilesDialog : public QDialog
{
public:
    explicit ProfilesDialog(QWidget *parent = nullptr);

    /// Shows the (single) dialog
    static void showDialog(QWidget *parent);

private:
    void refresh();
    QString selectedID() const;
    void updateButtons();

    void copyFromSelected();
    void exportSelected();
    void importIntoSelected();
    void deleteSelected();

    QListWidget *list_;
    QLabel *hint_;
    QPushButton *copyButton_;
    QPushButton *exportButton_;
    QPushButton *importButton_;
    QPushButton *deleteButton_;

    pajlada::Signals::SignalHolder signalHolder_;
};

}  // namespace chatterino
