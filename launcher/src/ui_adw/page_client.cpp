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


#include "page_client.h"
#include "app.h"
#include "i18n.h"
#include "session_facts.h"
#include "settings.h"
#include "widgets.h"

#include "asset_download.h"

#include <string>

namespace tuxblox {

namespace {

GtkWidget *dropDown(const char *const *ppItems) {
    GtkWidget *pDrop = gtk_drop_down_new_from_strings(ppItems);
    gtk_widget_add_css_class(pDrop, "tbx-dropdown");
    gtk_widget_set_valign(pDrop, GTK_ALIGN_CENTER);
    gtk_widget_set_size_request(pDrop, 150, -1);
    return pDrop;
}

GtkWidget *sectionBox(const std::string &caption, GtkWidget *pCard) {
    GtkWidget *pBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_append(GTK_BOX(pBox), tbxLabel(caption, "tbx-caption"));
    gtk_box_append(GTK_BOX(pBox), pCard);
    return pBox;
}

} // namespace

ClientPage::ClientPage(App &app) : app_(app) {
    GtkWidget *pCards = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_box_set_homogeneous(GTK_BOX(pCards), TRUE);
    gtk_box_append(GTK_BOX(pCards), buildCard(player_, "Roblox Player"));
    gtk_box_append(GTK_BOX(pCards), buildCard(studio_, "Roblox Studio"));

    pProgressLabel_ = GTK_LABEL(tbxLabel("", "tbx-row-subtitle"));
    pProgress_ = gtk_progress_bar_new();
    GtkWidget *pProgressBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_append(GTK_BOX(pProgressBox), GTK_WIDGET(pProgressLabel_));
    gtk_box_append(GTK_BOX(pProgressBox), pProgress_);
    gtk_widget_set_visible(pProgressBox, FALSE);
    g_object_set_data(G_OBJECT(pProgress_), "tuxblox-box", pProgressBox);

    pError_ = errorLabel();

    GtkWidget *pBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 18);
    gtk_widget_set_margin_start(pBox, 24);
    gtk_widget_set_margin_end(pBox, 24);
    gtk_widget_set_margin_top(pBox, 18);
    gtk_widget_set_margin_bottom(pBox, 18);
    gtk_box_append(GTK_BOX(pBox), pCards);
    gtk_box_append(GTK_BOX(pBox), pProgressBox);
    gtk_box_append(GTK_BOX(pBox), pError_);
    gtk_box_append(GTK_BOX(pBox), sectionBox(i18n::tr("Channel"), buildChannel()));
    gtk_box_append(GTK_BOX(pBox), sectionBox(i18n::tr("Storage"), buildStorage()));

    pRoot_ = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pRoot_), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(pRoot_), pBox);
    gtk_widget_add_css_class(pRoot_, "tbx-page");
}

GtkWidget *ClientPage::widget() const { return pRoot_; }

GtkWidget *ClientPage::buildCard(Card &card, const char *pTitle) {
    GtkWidget *pCaption = tbxLabel(pTitle, "tbx-row-subtitle");
    card.pCaption = GTK_LABEL(pCaption);
    gtk_label_set_ellipsize(GTK_LABEL(pCaption), PANGO_ELLIPSIZE_END);

    GtkWidget *pVersion = tbxLabel("", "tbx-client-version");
    card.pVersion = GTK_LABEL(pVersion);
    gtk_label_set_ellipsize(GTK_LABEL(pVersion), PANGO_ELLIPSIZE_END);

    card.pReinstall = gtk_button_new_with_label(i18n::tr("Reinstall"));
    gtk_widget_add_css_class(card.pReinstall, "tbx-btn-outline");
    gtk_widget_add_css_class(card.pReinstall, "tbx-btn-sm");
    g_object_set_data(G_OBJECT(card.pReinstall), "tuxblox-card", &card);
    g_signal_connect(card.pReinstall, "clicked", G_CALLBACK(onReinstall), this);

    card.pUninstall = gtk_button_new_with_label(i18n::tr("Uninstall"));
    gtk_widget_add_css_class(card.pUninstall, "tbx-btn-uninstall");
    gtk_widget_add_css_class(card.pUninstall, "tbx-btn-sm");
    g_object_set_data(G_OBJECT(card.pUninstall), "tuxblox-card", &card);
    g_signal_connect(card.pUninstall, "clicked", G_CALLBACK(onUninstall), this);

    GtkWidget *pContent = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(pContent), iconImage(kAssetDownload, kAssetDownloadLen, 15));
    gtk_box_append(GTK_BOX(pContent), gtk_label_new(i18n::tr("Download")));
    card.pDownload = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(card.pDownload), pContent);
    gtk_widget_add_css_class(card.pDownload, "tbx-btn-primary");
    gtk_widget_add_css_class(card.pDownload, "tbx-btn-sm");
    g_object_set_data(G_OBJECT(card.pDownload), "tuxblox-card", &card);
    g_signal_connect(card.pDownload, "clicked", G_CALLBACK(onReinstall), this);

    GtkWidget *pActions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(pActions), card.pReinstall);
    gtk_box_append(GTK_BOX(pActions), card.pUninstall);
    gtk_box_append(GTK_BOX(pActions), card.pDownload);

    GtkWidget *pInner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start(pInner, 18);
    gtk_widget_set_margin_end(pInner, 18);
    gtk_widget_set_margin_top(pInner, 16);
    gtk_widget_set_margin_bottom(pInner, 16);
    gtk_box_append(GTK_BOX(pInner), pCaption);
    gtk_box_append(GTK_BOX(pInner), pVersion);
    gtk_box_append(GTK_BOX(pInner), pActions);
    gtk_widget_set_margin_top(pActions, 8);

    GtkWidget *pCard = tbxCard();
    gtk_box_append(GTK_BOX(pCard), pInner);
    return pCard;
}

GtkWidget *ClientPage::settingRow(const std::string &title, const std::string &subtitle,
                                  GtkWidget *pControl) {
    GtkWidget *pText = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_set_hexpand(pText, TRUE);
    gtk_widget_set_valign(pText, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(pText), tbxLabel(title, "tbx-row-title"));
    if (!subtitle.empty()) gtk_box_append(GTK_BOX(pText), tbxLabel(subtitle, "tbx-row-subtitle"));

    GtkWidget *pRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_add_css_class(pRow, "tbx-setting-row");
    gtk_box_append(GTK_BOX(pRow), pText);
    gtk_box_append(GTK_BOX(pRow), pControl);
    return pRow;
}

GtkWidget *ClientPage::buildChannel() {
    GtkWidget *pPill = tbxLabel("", "tbx-pill");
    pChannelPill_ = GTK_LABEL(pPill);
    gtk_widget_set_valign(pPill, GTK_ALIGN_CENTER);

    const char *pChoices[] = {nullptr, nullptr, nullptr, nullptr};
    pChoices[0] = i18n::tr("Allow");
    pChoices[1] = i18n::tr("Ask");
    pChoices[2] = i18n::tr("Block");
    pChannelChoice_ = dropDown(pChoices);
    g_signal_connect(pChannelChoice_, "notify::selected", G_CALLBACK(onChannelChanged), this);

    GtkWidget *pCard = tbxCard();
    gtk_box_append(GTK_BOX(pCard),
                   settingRow(i18n::tr("Current channel"), i18n::tr("Set by Roblox's own installer"), pPill));
    gtk_box_append(GTK_BOX(pCard), tbxRowSeparator());
    gtk_box_append(GTK_BOX(pCard),
                   settingRow(i18n::tr("When Roblox changes your channel"),
                              i18n::tr("Ask shows a prompt each time. Allow or Block skips it."),
                              pChannelChoice_));
    return pCard;
}

GtkWidget *ClientPage::buildStorage() {
    GtkWidget *pSize = tbxLabel("", "tbx-stat-label");
    pCacheSize_ = GTK_LABEL(pSize);
    gtk_widget_set_valign(pSize, GTK_ALIGN_CENTER);

    pClearCache_ = gtk_button_new_with_label(i18n::tr("Clear cache"));
    gtk_widget_add_css_class(pClearCache_, "tbx-btn-outline");
    gtk_widget_add_css_class(pClearCache_, "tbx-btn-sm");
    g_signal_connect(pClearCache_, "clicked", G_CALLBACK(onClearCache), this);

    GtkWidget *pRight = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_box_append(GTK_BOX(pRight), pSize);
    gtk_box_append(GTK_BOX(pRight), pClearCache_);

    GtkWidget *pCard = tbxCard();
    gtk_box_append(GTK_BOX(pCard),
                   settingRow(i18n::tr("Clear client cache"),
                              i18n::tr("Removes Roblox's cached files. They're created again when needed."),
                              pRight));
    return pCard;
}

void ClientPage::setCard(Card &card, const AppVersions &versions, bool busy) {
    std::string caption = card.target == LaunchTarget::Player ? "Roblox Player" : "Roblox Studio";
    std::string version;
    for (const InstalledVersion &installed : versions.installed) {
        if (installed.hash != versions.activeHash) continue;
        version = installed.versionString.empty() ? installed.hash : installed.versionString;
        if (!installed.channel.empty()) caption += " \xC2\xB7 " + installed.channel;
        break;
    }
    const bool installed = !version.empty();
    if (!installed) version = i18n::tr("Not installed");

    if (card.applied && card.appliedVersion == version && card.appliedCaption == caption &&
        card.appliedInstalled == installed) {
        gtk_widget_set_sensitive(card.pReinstall, !busy);
        gtk_widget_set_sensitive(card.pUninstall, !busy);
        gtk_widget_set_sensitive(card.pDownload, !busy);
        return;
    }
    card.applied = true;
    card.appliedVersion = version;
    card.appliedCaption = caption;
    card.appliedInstalled = installed;

    setLabelText(card.pCaption, caption);
    setLabelText(card.pVersion, version);
    gtk_widget_remove_css_class(GTK_WIDGET(card.pVersion), installed ? "tbx-text-muted" : "tbx-text");
    gtk_widget_add_css_class(GTK_WIDGET(card.pVersion), installed ? "tbx-text" : "tbx-text-muted");
    gtk_widget_set_visible(card.pReinstall, installed);
    gtk_widget_set_visible(card.pUninstall, installed);
    gtk_widget_set_visible(card.pDownload, !installed);
    gtk_widget_set_sensitive(card.pReinstall, !busy);
    gtk_widget_set_sensitive(card.pUninstall, !busy);
    gtk_widget_set_sensitive(card.pDownload, !busy);
}

void ClientPage::update(const AppSnapshot &snap) {
    const bool busy = snap.versionInstall.phase != VersionInstallPhase::Idle &&
                      snap.versionInstall.phase != VersionInstallPhase::Done &&
                      snap.versionInstall.phase != VersionInstallPhase::Error;
    setCard(player_, snap.versions.player, busy);
    setCard(studio_, snap.versions.studio, busy);

    auto *pProgressBox = GTK_WIDGET(g_object_get_data(G_OBJECT(pProgress_), "tuxblox-box"));
    gtk_widget_set_visible(pProgressBox, busy);
    if (busy) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pProgress_), snap.versionInstall.fraction);
        setLabelText(pProgressLabel_, i18n::tr("Downloading the Roblox client"));
    }
    showError(pError_, snap.versionInstall.errorMessage);

    std::string channel;
    for (const AppVersions *pVersions : {&snap.versions.player, &snap.versions.studio}) {
        for (const InstalledVersion &installed : pVersions->installed) {
            if (installed.hash == pVersions->activeHash && !installed.channel.empty()) {
                channel = installed.channel;
            }
        }
    }
    setLabelText(pChannelPill_, channel.empty() ? i18n::tr("unknown") : channel);

    unsigned selected = 1;
    for (unsigned i = 0; i < 3; ++i) {
        if (snap.settings.robloxChannelChange == kChannelChangeChoices[i]) selected = i;
    }
    if (gtk_drop_down_get_selected(GTK_DROP_DOWN(pChannelChoice_)) != selected) {
        settingChannel_ = true;
        gtk_drop_down_set_selected(GTK_DROP_DOWN(pChannelChoice_), selected);
        settingChannel_ = false;
    }

    // The size is measured on its own thread, so it is asked for once rather than on every poll.
    if (!askedCacheSize_) {
        askedCacheSize_ = true;
        app_.requestClientCacheSize();
    }
    if (!snap.clientCacheError.empty()) {
        setLabelText(pCacheSize_, snap.clientCacheError);
    } else if (snap.clientCacheBytes) {
        setLabelText(pCacheSize_, formatBytes(*snap.clientCacheBytes));
    } else {
        setLabelText(pCacheSize_, i18n::tr("measuring"));
    }
    gtk_widget_set_sensitive(pClearCache_, snap.clientCacheBytes.has_value());
}

void ClientPage::onReinstall(GtkButton *pButton, gpointer data) {
    auto *pSelf = static_cast<ClientPage *>(data);
    auto *pCard = static_cast<Card *>(g_object_get_data(G_OBJECT(pButton), "tuxblox-card"));
    pSelf->app_.requestInstallVersion(pCard->target, VersionSelectMode::Latest, "live");
}

void ClientPage::onUninstall(GtkButton *pButton, gpointer data) {
    auto *pSelf = static_cast<ClientPage *>(data);
    auto *pCard = static_cast<Card *>(g_object_get_data(G_OBJECT(pButton), "tuxblox-card"));
    const LaunchTarget target = pCard->target;
    const std::string name = target == LaunchTarget::Player ? "Roblox Player" : "Roblox Studio";
    confirmDestructive(
        GTK_WIDGET(pButton), i18n::trf("Remove {0}?", {name}),
        i18n::tr("The client is deleted from the virtual drive. Launching installs it again."),
        i18n::tr("Uninstall"), [pSelf, target]() {
            const AppSnapshot snap = pSelf->app_.snapshot();
            const AppVersions &versions =
                target == LaunchTarget::Player ? snap.versions.player : snap.versions.studio;
            for (const InstalledVersion &installed : versions.installed) {
                pSelf->app_.requestDeleteVersion(target, installed.hash);
            }
        });
}

void ClientPage::onChannelChanged(GObject *pDropdown, GParamSpec *, gpointer data) {
    auto *pSelf = static_cast<ClientPage *>(data);
    if (pSelf->settingChannel_) return;
    const unsigned selected = gtk_drop_down_get_selected(GTK_DROP_DOWN(pDropdown));
    if (selected >= 3) return;
    Settings updated = pSelf->app_.snapshot().settings;
    updated.robloxChannelChange = kChannelChangeChoices[selected];
    pSelf->app_.updateSettings(updated);
}

void ClientPage::onClearCache(GtkButton *pButton, gpointer data) {
    auto *pSelf = static_cast<ClientPage *>(data);
    confirmDestructive(GTK_WIDGET(pButton), i18n::tr("Clear the client cache?"),
                       i18n::tr("Roblox creates these files again when it needs them."),
                       i18n::tr("Clear cache"), [pSelf]() { pSelf->app_.requestClearClientCache(); });
}

} // namespace tuxblox
