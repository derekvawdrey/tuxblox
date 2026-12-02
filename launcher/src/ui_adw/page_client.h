// TuxBlox - Linux Compatibility Layer for the Roblox Engine
// Copyright (C) 2026 TuxBlox Developers
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.


#pragma once
#include "page.h"

#include <string>

// Third Parties
#include <adwaita.h>

namespace tuxblox {

class ClientPage : public Page {
public:
    explicit ClientPage(App &app);
    GtkWidget *widget() const override;
    void update(const AppSnapshot &snap) override;

private:
    struct Card {
        LaunchTarget target;
        GtkLabel *pCaption = nullptr;
        GtkLabel *pVersion = nullptr;
        GtkWidget *pReinstall = nullptr;
        GtkWidget *pUninstall = nullptr;
        GtkWidget *pDownload = nullptr;
        std::string appliedVersion;
        std::string appliedCaption;
        bool appliedInstalled = false;
        bool applied = false;
    };

    GtkWidget *buildCard(Card &card, const char *pTitle);
    void setCard(Card &card, const AppVersions &versions, bool busy);
    GtkWidget *buildChannel();
    GtkWidget *buildStorage();
    GtkWidget *settingRow(const std::string &title, const std::string &subtitle, GtkWidget *pControl);

    static void onReinstall(GtkButton *pButton, gpointer data);
    static void onUninstall(GtkButton *pButton, gpointer data);
    static void onChannelChanged(GObject *pDropdown, GParamSpec *pSpec, gpointer data);
    static void onClearCache(GtkButton *pButton, gpointer data);

    App &app_;
    GtkWidget *pRoot_ = nullptr;
    GtkLabel *pChannelPill_ = nullptr;
    GtkWidget *pChannelChoice_ = nullptr;
    GtkLabel *pCacheSize_ = nullptr;
    GtkWidget *pClearCache_ = nullptr;
    GtkWidget *pProgress_ = nullptr;
    GtkLabel *pProgressLabel_ = nullptr;
    GtkWidget *pError_ = nullptr;
    bool askedCacheSize_ = false;
    bool settingChannel_ = false;
    Card player_{LaunchTarget::Player};
    Card studio_{LaunchTarget::Studio};
};

} // namespace tuxblox
