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

#include "page_sessions.h"
#include "i18n.h"

#include "asset_chevron_down.h"
#include "asset_chevron_up.h"
#include "asset_close.h"
#include "asset_copy.h"
#include "asset_filter.h"
#include "asset_folder.h"
#include "asset_roblox_player.h"
#include "asset_roblox_studio.h"
#include "asset_save.h"
#include "asset_search.h"
#include "asset_stop.h"
#include "open_url.h"
#include "session_facts.h"
#include "widgets.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

namespace tuxblox {

namespace {

// The log is read as columns, so it is pinned to the face TuxBlox ships rather than to whatever the machine calls monospace -- on some that is a font which draws a 7 as a bare slash.
// Carried in the page's own provider rather than the palette's, because the palette is skipped entirely on the grey theme and these are structural rather than decorative.
void installPageStyles() {
    static bool done = false;
    if (done) return;
    done = true;
    GtkCssProvider *pProvider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(pProvider,
        "textview.tbx-log-view, textview.tbx-log-view text {"
        " font-family: \"JetBrains Mono\", monospace; font-size: 11px;"
        " background: none; background-color: transparent; color: @tbx_text; }\n"
        ".tbx-log-view text selection { background-color: @tbx_green_solid; }\n");
    gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(pProvider),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(pProvider);
}

GtkWidget *iconButton(const unsigned char *pIcon, size_t length, const char *pTooltip) {
    GtkWidget *pButton = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(pButton), iconImage(pIcon, length, 16));
    gtk_widget_add_css_class(pButton, "flat");
    gtk_widget_set_tooltip_text(pButton, pTooltip);
    return pButton;
}

bool carriesUrl(const std::string &line) {
    return line.find("http://") != std::string::npos || line.find("https://") != std::string::npos;
}

GtkWidget *labelledIconButton(const unsigned char *pIcon, size_t length, const std::string &label) {
    GtkWidget *pContent = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
    gtk_box_append(GTK_BOX(pContent), iconImage(pIcon, length, 15));
    gtk_box_append(GTK_BOX(pContent), gtk_label_new(label.c_str()));
    GtkWidget *pButton = gtk_button_new();
    gtk_button_set_child(GTK_BUTTON(pButton), pContent);
    gtk_widget_add_css_class(pButton, "tbx-btn-outline");
    gtk_widget_add_css_class(pButton, "tbx-btn-sm");
    return pButton;
}

} // namespace

SessionsPage::SessionsPage(App &app) : app_(app) {
    installPageStyles();

    GtkWidget *pColumns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_vexpand(pColumns, TRUE);
    gtk_box_append(GTK_BOX(pColumns), buildList());
    gtk_box_append(GTK_BOX(pColumns), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_box_append(GTK_BOX(pColumns), buildLogPane());

    // The page carries a bar of its own, which runs straight into the window's without a line between them.
    pRoot_ = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(pRoot_), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    gtk_box_append(GTK_BOX(pRoot_), pColumns);
}

GtkWidget *SessionsPage::widget() const {
    return pRoot_;
}

GtkWidget *SessionsPage::buildList() {
    GtkWidget *pColumn = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    // A floor, not a fixed width: the window can be taken down to 640 across and the list has to give way rather than hold it open.
    gtk_widget_set_size_request(pColumn, 292, -1);

    pListBox_ = gtk_list_box_new();
    gtk_widget_add_css_class(pListBox_, "tbx-session-list");
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(pListBox_), GTK_SELECTION_SINGLE);
    g_signal_connect(pListBox_, "row-activated", G_CALLBACK(onRowActivated), this);

    pEmpty_ = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(pEmpty_), TRUE);
    gtk_label_set_justify(GTK_LABEL(pEmpty_), GTK_JUSTIFY_CENTER);
    gtk_widget_add_css_class(pEmpty_, "dim-label");
    gtk_widget_set_margin_start(pEmpty_, 14);
    gtk_widget_set_margin_end(pEmpty_, 14);
    gtk_widget_set_margin_top(pEmpty_, 24);
    gtk_widget_set_visible(pEmpty_, FALSE);

    GtkWidget *pInner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(pInner), pEmpty_);
    gtk_box_append(GTK_BOX(pInner), pListBox_);

    GtkWidget *pScroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pScroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(pScroll), pInner);
    gtk_widget_set_vexpand(pScroll, TRUE);
    gtk_widget_set_margin_start(pScroll, 14);
    gtk_widget_set_margin_end(pScroll, 14);
    gtk_widget_set_margin_top(pScroll, 16);
    gtk_box_append(GTK_BOX(pColumn), pScroll);
    return pColumn;
}

GtkWidget *SessionsPage::toggleButton(Toggle &toggle, const char *pLabel, bool on) {
    toggle.pButton = gtk_toggle_button_new_with_label(pLabel);
    toggle.on = on;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(toggle.pButton), on);
    gtk_widget_add_css_class(toggle.pButton, "flat");
    gtk_widget_add_css_class(toggle.pButton, "log-toggle");
    g_object_set_data(G_OBJECT(toggle.pButton), "tuxblox-toggle", &toggle);
    g_signal_connect(toggle.pButton, "clicked", G_CALLBACK(onToggle), this);
    return toggle.pButton;
}

GtkWidget *SessionsPage::filterCheck(const char *pLabel, bool &flag) {
    GtkWidget *pCheck = gtk_check_button_new_with_label(pLabel);
    gtk_check_button_set_active(GTK_CHECK_BUTTON(pCheck), flag);
    g_object_set_data(G_OBJECT(pCheck), "tuxblox-filter", &flag);
    g_signal_connect(pCheck, "toggled", G_CALLBACK(onFilterToggled), this);
    return pCheck;
}

GtkWidget *SessionsPage::buildFilterButton() {
    GtkWidget *pList = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_box_append(GTK_BOX(pList), filterCheck(i18n::tr("Errors"), filter_.errors));
    gtk_box_append(GTK_BOX(pList), filterCheck(i18n::tr("Warnings"), filter_.warnings));
    gtk_box_append(GTK_BOX(pList), filterCheck(i18n::tr("Game output"), filter_.gameOutput));
    gtk_box_append(GTK_BOX(pList), filterCheck(i18n::tr("Info"), filter_.info));
    gtk_box_append(GTK_BOX(pList), filterCheck(i18n::tr("TuxBlox"), filter_.tuxblox));

    GtkWidget *pPopover = gtk_popover_new();
    gtk_popover_set_child(GTK_POPOVER(pPopover), pList);

    GtkWidget *pButton = gtk_menu_button_new();
    gtk_menu_button_set_child(GTK_MENU_BUTTON(pButton), iconImage(kAssetFilter, kAssetFilterLen, 18));
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(pButton), pPopover);
    gtk_widget_add_css_class(pButton, "flat");
    gtk_widget_set_tooltip_text(pButton, i18n::tr("Choose which lines the log shows"));
    return pButton;
}

GtkWidget *SessionsPage::buildFindBar() {
    GtkWidget *pBar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_margin_top(pBar, 2);

    follow_.on = true;
    wrap_.on = true;
    tidy_.on = true;
    gtk_box_append(GTK_BOX(pBar), buildFilterButton());

    pFind_ = gtk_search_entry_new();
    gtk_search_entry_set_placeholder_text(GTK_SEARCH_ENTRY(pFind_), i18n::tr("Find in log"));
    gtk_widget_set_size_request(pFind_, 220, -1);
    g_signal_connect(pFind_, "changed", G_CALLBACK(onFindChanged), this);
    gtk_box_append(GTK_BOX(pBar), pFind_);

    GtkWidget *pCount = gtk_label_new("");
    pFindCount_ = GTK_LABEL(pCount);
    gtk_widget_add_css_class(pCount, "dim-label");
    gtk_widget_add_css_class(pCount, "caption");
    gtk_box_append(GTK_BOX(pBar), pCount);

    GtkWidget *pPrevious = iconButton(kAssetChevronUp, kAssetChevronUpLen, i18n::tr("Previous match"));
    g_object_set_data(G_OBJECT(pPrevious), "tuxblox-step", GINT_TO_POINTER(-1));
    g_signal_connect(pPrevious, "clicked", G_CALLBACK(onFindStep), this);
    gtk_box_append(GTK_BOX(pBar), pPrevious);

    GtkWidget *pNext = iconButton(kAssetChevronDown, kAssetChevronDownLen, i18n::tr("Next match"));
    g_object_set_data(G_OBJECT(pNext), "tuxblox-step", GINT_TO_POINTER(1));
    g_signal_connect(pNext, "clicked", G_CALLBACK(onFindStep), this);
    gtk_box_append(GTK_BOX(pBar), pNext);

    GtkWidget *pSpacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(pSpacer, TRUE);
    gtk_box_append(GTK_BOX(pBar), pSpacer);

    GtkWidget *pSize = tbxLabel("", "tbx-stat-label");
    pSize_ = GTK_LABEL(pSize);
    gtk_widget_set_valign(pSize, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(pBar), pSize);

    // Reading back through a log that is still being written should not keep yanking you to the bottom, so following stops until you ask for it again.
    pJumpToEnd_ = gtk_button_new_with_label(i18n::tr("Jump to the end"));
    gtk_widget_add_css_class(pJumpToEnd_, "flat");
    gtk_widget_add_css_class(pJumpToEnd_, "log-toggle");
    gtk_widget_set_visible(pJumpToEnd_, FALSE);
    g_signal_connect(pJumpToEnd_, "clicked", G_CALLBACK(onJumpToEnd), this);
    gtk_box_append(GTK_BOX(pBar), pJumpToEnd_);

    // How wide the window is stays the reader's choice: the bar holds a button that comes and
    // goes, and a window that grew and shrank with it was the result.
    GtkWidget *pBarScroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pBarScroll), GTK_POLICY_EXTERNAL, GTK_POLICY_NEVER);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(pBarScroll), FALSE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(pBarScroll), pBar);
    gtk_widget_set_size_request(pBarScroll, 80, -1);
    return pBarScroll;
}

GtkWidget *SessionsPage::buildDetailHeader() {
    GtkWidget *pName = tbxLabel(i18n::tr("No session selected"), "tbx-detail-name");
    pName_ = GTK_LABEL(pName);
    gtk_label_set_ellipsize(GTK_LABEL(pName), PANGO_ELLIPSIZE_END);

    GtkWidget *pMetaInline = tbxLabel("", "tbx-row-subtitle");
    pMeta_ = GTK_LABEL(pMetaInline);
    gtk_label_set_ellipsize(GTK_LABEL(pMetaInline), PANGO_ELLIPSIZE_END);

    GtkWidget *pSources = tbxLabel("", "tbx-row-subtitle");
    pSources_ = GTK_LABEL(pSources);
    gtk_widget_set_visible(pSources, FALSE);
    gtk_label_set_ellipsize(GTK_LABEL(pSources), PANGO_ELLIPSIZE_MIDDLE);

    GtkWidget *pText = gtk_box_new(GTK_ORIENTATION_VERTICAL, 3);
    gtk_widget_set_hexpand(pText, TRUE);
    gtk_box_append(GTK_BOX(pText), pName);
    gtk_box_append(GTK_BOX(pText), pMetaInline);
    gtk_box_append(GTK_BOX(pText), pSources);

    GtkWidget *pState = gtk_label_new("");
    pState_ = GTK_LABEL(pState);
    gtk_widget_add_css_class(pState, "tbx-pill");
    gtk_widget_set_valign(pState, GTK_ALIGN_CENTER);
    gtk_widget_set_visible(pState, FALSE);

    pStop_ = gtk_button_new_with_label(i18n::tr("Stop"));
    gtk_widget_add_css_class(pStop_, "tbx-btn-danger");
    gtk_widget_add_css_class(pStop_, "tbx-btn-sm");
    gtk_widget_set_valign(pStop_, GTK_ALIGN_CENTER);
    gtk_widget_set_visible(pStop_, FALSE);
    g_signal_connect(pStop_, "clicked", G_CALLBACK(onStopClicked), this);

    GtkWidget *pRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_append(GTK_BOX(pRow), pText);
    gtk_box_append(GTK_BOX(pRow), pState);
    gtk_box_append(GTK_BOX(pRow), pStop_);
    return pRow;
}

GtkWidget *SessionsPage::buildStatCards() {
    GtkWidget *pRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_box_set_homogeneous(GTK_BOX(pRow), TRUE);
    const char *pCaptions[] = {"Uptime", "Memory", "CPU"};
    GtkLabel **ppTargets[] = {&pStatUptime_, &pStatMemory_, &pStatCpu_};
    for (int i = 0; i < 3; ++i) {
        GtkWidget *pValue = tbxLabel("--", "tbx-stat-value");
        *ppTargets[i] = GTK_LABEL(pValue);
        GtkWidget *pInner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        gtk_widget_set_margin_start(pInner, 16);
        gtk_widget_set_margin_end(pInner, 16);
        gtk_widget_set_margin_top(pInner, 13);
        gtk_widget_set_margin_bottom(pInner, 13);
        gtk_box_append(GTK_BOX(pInner), tbxLabel(i18n::tr(pCaptions[i]), "tbx-stat-label"));
        gtk_box_append(GTK_BOX(pInner), pValue);
        GtkWidget *pCard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        gtk_widget_add_css_class(pCard, "tbx-stat");
        gtk_box_append(GTK_BOX(pCard), pInner);
        gtk_box_append(GTK_BOX(pRow), pCard);
    }
    return pRow;
}

void SessionsPage::drawChart(GtkDrawingArea *, cairo_t *pCairo, int width, int height, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    const std::vector<double> &samples = pSelf->chartSamples_;
    if (samples.size() < 2) return;
    double top = samples.front();
    double floorValue = samples.front();
    for (double value : samples) {
        top = std::max(top, value);
        floorValue = std::min(floorValue, value);
    }
    // Scaled between what it actually reached, or a line that never left its band would read as flat.
    const double span = top - floorValue > 1.0 ? (top - floorValue) * 1.15 : 1.0;
    floorValue -= (span - (top - floorValue)) / 2.0;

    cairo_set_source_rgb(pCairo, 0x3c / 255.0, 0xcf / 255.0, 0x8e / 255.0);
    cairo_set_line_width(pCairo, 1.6);
    cairo_set_line_join(pCairo, CAIRO_LINE_JOIN_ROUND);
    const double step = static_cast<double>(width) / static_cast<double>(samples.size() - 1);
    for (size_t i = 0; i < samples.size(); ++i) {
        const double x = step * static_cast<double>(i);
        const double y = height - ((samples[i] - floorValue) / span) * (height - 4.0) - 2.0;
        if (i == 0) {
            cairo_move_to(pCairo, x, y);
        } else {
            cairo_line_to(pCairo, x, y);
        }
    }
    cairo_stroke(pCairo);
}

GtkWidget *SessionsPage::buildMemoryCard() {
    GtkWidget *pPeak = tbxLabel("", "tbx-stat-label");
    pPeak_ = GTK_LABEL(pPeak);
    gtk_label_set_xalign(GTK_LABEL(pPeak), 1.0f);

    GtkWidget *pTitle = tbxLabel(i18n::tr("Memory usage"), "tbx-stat-label");
    gtk_widget_set_hexpand(pTitle, TRUE);

    GtkWidget *pHead = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_append(GTK_BOX(pHead), pTitle);
    gtk_box_append(GTK_BOX(pHead), pPeak);

    pChart_ = gtk_drawing_area_new();
    gtk_widget_set_size_request(pChart_, -1, 52);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(pChart_), drawChart, this, nullptr);

    GtkWidget *pInner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(pInner, 16);
    gtk_widget_set_margin_end(pInner, 16);
    gtk_widget_set_margin_top(pInner, 12);
    gtk_widget_set_margin_bottom(pInner, 12);
    gtk_box_append(GTK_BOX(pInner), pHead);
    gtk_box_append(GTK_BOX(pInner), pChart_);

    GtkWidget *pCard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(pCard, "tbx-stat");
    gtk_box_append(GTK_BOX(pCard), pInner);
    return pCard;
}

GtkWidget *SessionsPage::buildActions() {
    GtkWidget *pRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);

    GtkWidget *pFolder = labelledIconButton(kAssetFolder, kAssetFolderLen, i18n::tr("Open log folder"));
    g_signal_connect(pFolder, "clicked", G_CALLBACK(onFolderClicked), this);
    gtk_box_append(GTK_BOX(pRow), pFolder);

    GtkWidget *pCopy = labelledIconButton(kAssetCopy, kAssetCopyLen, i18n::tr("Copy diagnostics"));
    g_signal_connect(pCopy, "clicked", G_CALLBACK(onCopyClicked), this);
    gtk_box_append(GTK_BOX(pRow), pCopy);

    GtkWidget *pSave = labelledIconButton(kAssetSave, kAssetSaveLen, i18n::tr("Save the log to a file"));
    g_signal_connect(pSave, "clicked", G_CALLBACK(onSaveClicked), this);
    gtk_box_append(GTK_BOX(pRow), pSave);
    return pRow;
}

GtkWidget *SessionsPage::buildLogPane() {
    GtkWidget *pPane = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_set_hexpand(pPane, TRUE);
    gtk_widget_set_margin_start(pPane, 24);
    gtk_widget_set_margin_end(pPane, 24);
    gtk_widget_set_margin_top(pPane, 16);
    gtk_widget_set_margin_bottom(pPane, 16);

    gtk_box_append(GTK_BOX(pPane), buildDetailHeader());
    gtk_box_append(GTK_BOX(pPane), buildStatCards());
    gtk_box_append(GTK_BOX(pPane), buildMemoryCard());
    gtk_box_append(GTK_BOX(pPane), buildActions());

    GtkWidget *pView = gtk_text_view_new();
    pLog_ = GTK_TEXT_VIEW(pView);
    gtk_widget_add_css_class(pView, "tbx-log-view");
    gtk_text_view_set_editable(pLog_, FALSE);
    gtk_text_view_set_cursor_visible(pLog_, FALSE);
    gtk_text_view_set_wrap_mode(pLog_, GTK_WRAP_WORD_CHAR);
    gtk_text_view_set_left_margin(pLog_, 14);
    gtk_text_view_set_right_margin(pLog_, 14);
    gtk_text_view_set_top_margin(pLog_, 12);
    gtk_text_view_set_pixels_above_lines(pLog_, 1);
    gtk_text_view_set_pixels_below_lines(pLog_, 2);
    gtk_text_view_set_bottom_margin(pLog_, 12);
    pBuffer_ = gtk_text_view_get_buffer(pLog_);

    GtkGesture *pLineSelect = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(pLineSelect), GDK_BUTTON_PRIMARY);
    g_signal_connect(pLineSelect, "pressed", G_CALLBACK(onLogClick), this);
    gtk_widget_add_controller(pView, GTK_EVENT_CONTROLLER(pLineSelect));

    gtk_text_buffer_create_tag(pBuffer_, "time", "foreground", "#6b7687", nullptr);
    gtk_text_buffer_create_tag(pBuffer_, "warning", "foreground", "#e5c07b", nullptr);
    gtk_text_buffer_create_tag(pBuffer_, "error", "foreground", "#ff9b8f", nullptr);
    gtk_text_buffer_create_tag(pBuffer_, "ours", "foreground", "#9aa0aa", nullptr);
    gtk_text_buffer_create_tag(pBuffer_, "url", "foreground", "#e5c07b", nullptr);
    gtk_text_buffer_create_tag(pBuffer_, "match", "background", "#e5c07b", "foreground", "#0e0f12", nullptr);
    GtkTextIter start;
    gtk_text_buffer_get_end_iter(pBuffer_, &start);
    gtk_text_buffer_create_mark(pBuffer_, "tail", &start, FALSE);

    pLogScroll_ = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pLogScroll_), GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(pLogScroll_), FALSE);
    gtk_widget_add_css_class(pLogScroll_, "tbx-log");
    gtk_widget_set_size_request(pLogScroll_, 320, 120);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(pLogScroll_), pView);
    gtk_widget_set_vexpand(pLogScroll_, TRUE);
    gtk_box_append(GTK_BOX(pPane), pLogScroll_);

    g_signal_connect(gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(pLogScroll_)),
                     "value-changed", G_CALLBACK(onLogPositionChanged), this);

    gtk_box_append(GTK_BOX(pPane), buildFindBar());
    return pPane;
}


std::vector<SessionsPage::RenderedRow> SessionsPage::shapeOf(const SessionsView &view) {
    std::vector<RenderedRow> shape;
    for (const SessionRow &row : view.running) shape.push_back({row.pid, true, row.crashed});
    for (const SessionRow &row : view.ended) shape.push_back({row.pid, false, row.crashed});
    return shape;
}

void SessionsPage::updateMetaInPlace(const SessionsView &view) {
    size_t at = 0;
    for (const std::vector<SessionRow> *group : {&view.running, &view.ended}) {
        for (const SessionRow &row : *group) {
            if (at >= renderedMetas_.size()) return;
            if (gtk_label_get_text(renderedMetas_[at]) != row.meta) {
                gtk_label_set_text(renderedMetas_[at], row.meta.c_str());
            }
            ++at;
        }
    }
}

void SessionsPage::rebuildList(const SessionsView &view) {
    for (GtkWidget *pRow : rows_) gtk_list_box_remove(GTK_LIST_BOX(pListBox_), pRow);
    rows_.clear();
    renderedMetas_.clear();

    auto addCaption = [&](const std::string &text) {
        GtkWidget *pCaption = tbxLabel(text, "tbx-caption");
        gtk_widget_set_margin_top(pCaption, rows_.empty() ? 0 : 18);
        gtk_widget_set_margin_bottom(pCaption, 8);
        GtkWidget *pRow = gtk_list_box_row_new();
        gtk_list_box_row_set_selectable(GTK_LIST_BOX_ROW(pRow), FALSE);
        gtk_list_box_row_set_activatable(GTK_LIST_BOX_ROW(pRow), FALSE);
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(pRow), pCaption);
        gtk_list_box_append(GTK_LIST_BOX(pListBox_), pRow);
        rows_.push_back(pRow);
    };

    auto addRow = [&](const SessionRow &entry, GtkWidget *pChild) {
        GtkWidget *pRow = gtk_list_box_row_new();
        gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(pRow), pChild);
        g_object_set_data(G_OBJECT(pRow), "tuxblox-pid", GINT_TO_POINTER(entry.pid));
        gtk_list_box_append(GTK_LIST_BOX(pListBox_), pRow);
        rows_.push_back(pRow);
        if (entry.pid == selectedPid_) gtk_list_box_select_row(GTK_LIST_BOX(pListBox_), GTK_LIST_BOX_ROW(pRow));
    };

    if (!view.running.empty()) {
        addCaption(i18n::trf("Running \xC2\xB7 {0}", {std::to_string(view.running.size())}));
        for (const SessionRow &entry : view.running) {
            GtkWidget *pName = tbxLabel(entry.name, "tbx-title");
            gtk_label_set_ellipsize(GTK_LABEL(pName), PANGO_ELLIPSIZE_END);
            GtkWidget *pHead = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 9);
            gtk_box_append(GTK_BOX(pHead), tbxDot(7, "tbx-dot-green"));
            gtk_box_append(GTK_BOX(pHead), pName);

            GtkWidget *pMeta = tbxLabel(entry.meta, "tbx-row-subtitle");
            gtk_label_set_ellipsize(GTK_LABEL(pMeta), PANGO_ELLIPSIZE_END);
            renderedMetas_.push_back(GTK_LABEL(pMeta));

            GtkWidget *pCard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
            gtk_widget_add_css_class(pCard, "tbx-session-card");
            gtk_widget_set_margin_top(pCard, 3);
            gtk_widget_set_margin_bottom(pCard, 3);
            gtk_box_append(GTK_BOX(pCard), pHead);
            gtk_box_append(GTK_BOX(pCard), pMeta);
            addRow(entry, pCard);
        }
    }

    if (!view.ended.empty()) {
        addCaption(i18n::tr("History"));
        for (const SessionRow &entry : view.ended) {
            GtkWidget *pName = tbxLabel(entry.name, "tbx-history-name");
            gtk_label_set_ellipsize(GTK_LABEL(pName), PANGO_ELLIPSIZE_END);
            gtk_widget_set_hexpand(pName, TRUE);

            GtkWidget *pMeta = tbxLabel(entry.meta, entry.crashed ? "tbx-crashed" : "tbx-row-subtitle");
            gtk_label_set_xalign(GTK_LABEL(pMeta), 1.0f);
            renderedMetas_.push_back(GTK_LABEL(pMeta));

            GtkWidget *pBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
            gtk_widget_add_css_class(pBox, "tbx-history-row");
            gtk_box_append(GTK_BOX(pBox), pName);
            gtk_box_append(GTK_BOX(pBox), pMeta);
            addRow(entry, pBox);
        }
    }

    gtk_widget_set_visible(pEmpty_, !view.emptyMessage.empty());
    if (!view.emptyMessage.empty()) gtk_label_set_text(GTK_LABEL(pEmpty_), view.emptyMessage.c_str());
}

void SessionsPage::highlightSelectedRow() {
    for (GtkWidget *pRow : rows_) {
        if (GPOINTER_TO_INT(g_object_get_data(G_OBJECT(pRow), "tuxblox-pid")) != selectedPid_) continue;
        gtk_list_box_select_row(GTK_LIST_BOX(pListBox_), GTK_LIST_BOX_ROW(pRow));
        return;
    }
}

void SessionsPage::selectSession(int pid) {
    if (pid == selectedPid_) return;
    selectedPid_ = pid;
    highlightSelectedRow();
    entries_.clear();
    shownEntries_ = 0;
    matches_.clear();
    currentMatch_ = 0;
    pReader_.reset();
    readerCaptured_.clear();
    readerRoblox_.clear();
    readerScrolledAway_ = false;
    replacingText_ = false;
    gtk_text_buffer_set_text(pBuffer_, "", 0);
    gtk_label_set_text(pSources_, "");
    gtk_widget_set_visible(GTK_WIDGET(pSources_), FALSE);
    gtk_widget_set_tooltip_text(GTK_WIDGET(pName_), nullptr);
}

void SessionsPage::reconcileReader(const AppSnapshot &snap) {
    const Session *pSession = nullptr;
    for (const Session &session : snap.sessionList) {
        if (session.pid == selectedPid_) pSession = &session;
    }
    if (pSession == nullptr) return;

    // Once a session is over, TuxBlox appends Roblox's log onto the end of its own and deletes the original -- so the capture alone is the whole thing, and going on reading both would show Roblox's half a second time. The file going is what says that has happened: the merge runs after the session, so dropping it on the session ending instead emptied the pane of everything Roblox wrote until it did.
    const std::string wantCaptured = pSession->capturedLogPath;
    const bool merged = !pSession->running && !pSession->robloxLogPath.empty() &&
                        !std::filesystem::exists(pSession->robloxLogPath);
    const std::string wantRoblox = merged ? std::string() : pSession->robloxLogPath;

    if (pReader_ != nullptr && wantCaptured == readerCaptured_ && wantRoblox == readerRoblox_) return;

    pReader_ = std::make_unique<SessionLogReader>(wantCaptured, wantRoblox);
    // Which file is being read is not something to spend a line on, but it is what somebody filing a bug report needs, so it stays within reach.
    gtk_widget_set_tooltip_text(GTK_WIDGET(pName_), pReader_->describeSources().c_str());
    readerCaptured_ = wantCaptured;
    readerRoblox_ = wantRoblox;
    // Emptying the pane here would leave it blank until the new reader produces something, which reads as the log vanishing and coming back. A reader with no files to read has nothing coming, so that one is emptied at once.
    if (wantCaptured.empty() && wantRoblox.empty()) {
        entries_.clear();
        shownEntries_ = 0;
        gtk_text_buffer_set_text(pBuffer_, "", 0);
        replacingText_ = false;
    } else {
        replacingText_ = true;
    }
}

void SessionsPage::appendEntry(const LogEntry &entry) {
    // Left out of the buffer rather than made invisible, because a GtkTextView aborts the program when it turns a click inside an invisible paragraph back into a position.
    if (!filter_.shows(entry.category)) return;
    ++shownEntries_;

    GtkTextIter end;
    gtk_text_buffer_get_end_iter(pBuffer_, &end);
    // Raw shows the line as written, stamp and all, so there is no separate column to put the time in.
    if (tidy_.on && !entry.time.empty()) {
        gtk_text_buffer_insert_with_tags_by_name(pBuffer_, &end, (entry.time + "  ").c_str(), -1, "time", nullptr);
        gtk_text_buffer_get_end_iter(pBuffer_, &end);
    }

    const char *pTag = nullptr;
    if (entry.level == LogLevel::Error) {
        pTag = "error";
    } else if (entry.level == LogLevel::Warning) {
        pTag = "warning";
    } else if (carriesUrl(entry.raw)) {
        pTag = "url";
    } else if (entry.source == LogSource::TuxBlox) {
        pTag = "ours";
    }

    std::string body = tidy_.on ? entry.text : entry.raw;
    // The lines that continue a message are indented under it, so a traceback reads as one thing.
    const std::vector<std::string> &more = tidy_.on ? entry.continuation : entry.rawContinuation;
    for (const std::string &line : more) body += "\n    " + line;
    body += "\n";

    if (pTag != nullptr) {
        gtk_text_buffer_insert_with_tags_by_name(pBuffer_, &end, body.c_str(), -1, pTag, nullptr);
    } else {
        gtk_text_buffer_insert(pBuffer_, &end, body.c_str(), -1);
    }
}

void SessionsPage::applyFilter() {
    showEntries();
    refreshCount();
}

void SessionsPage::refreshCount() {
    // Saying only what got through would read as a log that is missing lines, so when the filter hides any it says so.
    const std::string count = shownEntries_ == entries_.size()
                                  ? i18n::trn("{} entry", "{} entries", static_cast<long long>(entries_.size()))
                                  : i18n::trf("{0} of {1} entries", {std::to_string(shownEntries_),
                                                                    std::to_string(entries_.size())});
    gtk_label_set_text(pSize_, (count + " \xC2\xB7 " +
                                std::to_string(gtk_text_buffer_get_char_count(pBuffer_) / 1024) + " KB").c_str());
}

void SessionsPage::showEntries() {
    gtk_text_buffer_set_text(pBuffer_, "", 0);
    shownEntries_ = 0;
    for (const LogEntry &entry : entries_) appendEntry(entry);
    applyFind();
    // Rebuilding puts the view back at the top, which is nowhere anybody wants to be. Scrolling here
    // rather than from an idle callback keeps it in the same frame as the rebuild, so the top is
    // never drawn; scroll_to_mark is made for this and completes once the new lines are laid out.
    readerScrolledAway_ = false;
    scrollToTail();
}

void SessionsPage::applyFind() {
    GtkTextIter start;
    GtkTextIter end;
    gtk_text_buffer_get_bounds(pBuffer_, &start, &end);
    gtk_text_buffer_remove_tag_by_name(pBuffer_, "match", &start, &end);

    const std::string query = gtk_editable_get_text(GTK_EDITABLE(pFind_));
    matches_.clear();
    if (query.empty()) {
        gtk_label_set_text(pFindCount_, "");
        return;
    }

    int found = 0;
    GtkTextIter from = start;
    for (;;) {
        GtkTextIter hitStart;
        GtkTextIter hitEnd;
        if (!gtk_text_iter_forward_search(
                &from, query.c_str(),
                static_cast<GtkTextSearchFlags>(GTK_TEXT_SEARCH_CASE_INSENSITIVE | GTK_TEXT_SEARCH_VISIBLE_ONLY),
                &hitStart, &hitEnd, nullptr)) {
            break;
        }
        gtk_text_buffer_apply_tag_by_name(pBuffer_, "match", &hitStart, &hitEnd);
        if (found == static_cast<int>(currentMatch_)) {
            gtk_text_view_scroll_to_iter(pLog_, &hitStart, 0.1, FALSE, 0.0, 0.0);
        }
        ++found;
        from = hitEnd;
    }

    if (found == 0) {
        gtk_label_set_text(pFindCount_, i18n::tr("no matches"));
        return;
    }
    if (currentMatch_ >= static_cast<size_t>(found)) currentMatch_ = 0;
    gtk_label_set_text(pFindCount_,
                       i18n::trf("{0} of {1}", {std::to_string(currentMatch_ + 1), std::to_string(found)}).c_str());
}

void SessionsPage::refreshHeader(const AppSnapshot &snap) {
    for (const Session &session : snap.sessionList) {
        if (session.pid != selectedPid_) continue;
        gtk_label_set_text(pName_, session.target == LaunchTarget::Player ? "Roblox Player" : "Roblox Studio");
        gtk_label_set_text(pState_, session.running ? i18n::tr("Running") : i18n::tr("Ended"));
        gtk_widget_set_visible(GTK_WIDGET(pState_), !session.running);
        gtk_widget_set_visible(pStop_, session.running);

        std::string meta;
        if (!session.endedReason.empty()) {
            meta = session.endedReason == "crashed" ? i18n::tr("crashed") : session.endedReason;
        }
        const AppVersions &versions =
            session.target == LaunchTarget::Player ? snap.versions.player : snap.versions.studio;
        for (const InstalledVersion &installed : versions.installed) {
            if (installed.hash != versions.activeHash || installed.versionString.empty()) continue;
            if (!meta.empty()) meta += " \xC2\xB7 ";
            meta += installed.versionString;
            break;
        }
        if (!meta.empty()) meta += " \xC2\xB7 ";
        meta += i18n::trf("PID {0}", {std::to_string(session.pid)});
        gtk_label_set_text(pMeta_, meta.c_str());

        const std::time_t now = std::time(nullptr);
        gtk_label_set_text(pStatUptime_, formatUptime(static_cast<long>(
            (session.running ? now : session.endedAt) - session.startedAt)).c_str());
        gtk_label_set_text(pStatMemory_,
                           session.residentBytes > 0 ? formatBytes(session.residentBytes).c_str() : "--");
        gtk_label_set_text(pStatCpu_,
                           session.cpuPercent
                               ? (std::to_string(static_cast<int>(*session.cpuPercent + 0.5)) + "%").c_str()
                               : "--");
        gtk_label_set_text(pPeak_, session.peakResidentBytes > 0
                                       ? i18n::trf("peak {0}", {formatBytes(session.peakResidentBytes)}).c_str()
                                       : "");
        chartSamples_.assign(session.memorySamples.begin(), session.memorySamples.end());
        gtk_widget_queue_draw(pChart_);
        return;
    }
    gtk_label_set_text(pName_, i18n::tr("No session selected"));
    gtk_label_set_text(pMeta_, "");
    gtk_label_set_text(pStatUptime_, "--");
    gtk_label_set_text(pStatMemory_, "--");
    gtk_label_set_text(pStatCpu_, "--");
    gtk_label_set_text(pPeak_, "");
    gtk_widget_set_visible(GTK_WIDGET(pState_), FALSE);
    gtk_widget_set_visible(pStop_, FALSE);
    chartSamples_.clear();
    gtk_widget_queue_draw(pChart_);
}

void SessionsPage::update(const AppSnapshot &snap) {
    const SessionsView all = sessionsView(snap.sessionList, std::time(nullptr));
    const SessionsView &shown = all;

    // Only when the sessions themselves change. Their ages change every second, and rewriting one label is not a reason to throw every row away and take the selection with it.
    const std::vector<RenderedRow> shape = shapeOf(shown);
    const bool sameShape = shape.size() == renderedShape_.size() && shown.emptyMessage == renderedEmpty_ &&
                           std::equal(shape.begin(), shape.end(), renderedShape_.begin(),
                                      [](const RenderedRow &a, const RenderedRow &b) {
                                          return a.pid == b.pid && a.running == b.running && a.crashed == b.crashed;
                                      });
    if (sameShape) {
        updateMetaInPlace(shown);
    } else {
        rebuildList(shown);
        renderedShape_ = shape;
        renderedEmpty_ = shown.emptyMessage;
    }

    // Somebody asked for a particular session, from Home or from a launch; that outranks whatever was being read.
    const int requested = app_.takeSessionToShow();
    if (requested != 0) selectSession(requested);

    // Nothing is selected yet, so the newest running session is a better first thing to look at than an empty pane.
    if (selectedPid_ == 0 && !shown.running.empty()) selectSession(shown.running.back().pid);
    if (!sameShape) highlightSelectedRow();
    refreshHeader(snap);
    if (selectedPid_ != 0) reconcileReader(snap);

    // Reading two files is only worth doing while somebody is looking at them; this runs on the window's own tick, which fires for every page whether it is on screen or not.
    if (snap.activeTab != Tab::Sessions || pReader_ == nullptr) return;

    // The button is the whole of it: offering the way back says more plainly than a line of text that following has stopped.
    gtk_widget_set_visible(pJumpToEnd_, follow_.on && readerScrolledAway_);

    std::vector<LogEntry> fresh = pReader_->pump();
    // A file that was cleared or replaced is about to hand back everything already on screen, and a
    // reader swapped for another replaces it the moment that one has something to show.
    if (pReader_->startedOver() || (replacingText_ && !fresh.empty())) {
        entries_.clear();
        shownEntries_ = 0;
        gtk_text_buffer_set_text(pBuffer_, "", 0);
        replacingText_ = false;
    }
    if (fresh.empty()) return;

    for (const LogEntry &entry : fresh) {
        entries_.push_back(entry);
        appendEntry(entry);
    }
    if (!renderedQuery_.empty()) applyFind();

    refreshCount();

    if (follow_.on && !readerScrolledAway_) scrollToTail();
}


void SessionsPage::onRowActivated(GtkListBox *, GtkListBoxRow *pRow, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    const int pid = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(pRow), "tuxblox-pid"));
    if (pid != 0) pSelf->selectSession(pid);
}

void SessionsPage::onToggle(GtkButton *pButton, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    auto *pToggle = static_cast<Toggle *>(g_object_get_data(G_OBJECT(pButton), "tuxblox-toggle"));
    pToggle->on = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pButton));

    gtk_text_view_set_wrap_mode(pSelf->pLog_, pSelf->wrap_.on ? GTK_WRAP_WORD_CHAR : GTK_WRAP_NONE);
    if (pToggle == &pSelf->tidy_) pSelf->showEntries();
}

void SessionsPage::onFilterToggled(GtkCheckButton *pCheck, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    auto *pFlag = static_cast<bool *>(g_object_get_data(G_OBJECT(pCheck), "tuxblox-filter"));
    if (pFlag == nullptr) return;
    *pFlag = gtk_check_button_get_active(pCheck) != FALSE;
    pSelf->applyFilter();
}

void SessionsPage::onStopClicked(GtkButton *, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    pSelf->app_.requestStopSession(pSelf->selectedPid_);
}

void SessionsPage::onRowStopClicked(GtkButton *pButton, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    pSelf->app_.requestStopSession(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(pButton), "tuxblox-pid")));
}

void SessionsPage::onCopyClicked(GtkButton *, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    GtkTextIter start;
    GtkTextIter end;
    gtk_text_buffer_get_bounds(pSelf->pBuffer_, &start, &end);
    char *pText = gtk_text_buffer_get_text(pSelf->pBuffer_, &start, &end, FALSE);
    gdk_clipboard_set_text(gtk_widget_get_clipboard(GTK_WIDGET(pSelf->pLog_)), pText);
    g_free(pText);
}

void SessionsPage::onSaveClicked(GtkButton *, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    GtkTextIter start;
    GtkTextIter end;
    gtk_text_buffer_get_bounds(pSelf->pBuffer_, &start, &end);
    char *pText = gtk_text_buffer_get_text(pSelf->pBuffer_, &start, &end, FALSE);

    const std::string target = std::string(g_get_home_dir()) + "/TuxBlox-session-" +
                               std::to_string(pSelf->selectedPid_) + ".log";
    std::ofstream(target) << pText;
    g_free(pText);
    gtk_label_set_text(pSelf->pSources_, i18n::trf("Saved to {0}", {target}).c_str());
    gtk_widget_set_visible(GTK_WIDGET(pSelf->pSources_), TRUE);
}

void SessionsPage::onFolderClicked(GtkButton *, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    for (const Session &session : pSelf->app_.snapshot().sessionList) {
        if (session.pid != pSelf->selectedPid_ || session.capturedLogPath.empty()) continue;
        const size_t slash = session.capturedLogPath.rfind('/');
        if (slash == std::string::npos) return;
        openUrl(("file://" + session.capturedLogPath.substr(0, slash)).c_str());
        return;
    }
}

void SessionsPage::onFindChanged(GtkEditable *pEditable, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    pSelf->renderedQuery_ = gtk_editable_get_text(pEditable);
    pSelf->currentMatch_ = 0;
    pSelf->applyFind();
}

void SessionsPage::scrollToTail() {
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(pBuffer_, &end);
    GtkTextMark *pTail = gtk_text_buffer_get_mark(pBuffer_, "tail");
    if (pTail == nullptr) return;
    gtk_text_buffer_move_mark(pBuffer_, pTail, &end);
    // Held at the bottom rather than merely brought into view, and finished from an idle: the view
    // lays its lines out later, so a line arriving as this runs leaves the first attempt short of
    // the end -- which is what used to leave the reader one line up after asking for the end.
    selfScrolling_ = true;
    gtk_text_view_scroll_to_mark(pLog_, pTail, 0.0, TRUE, 0.0, 1.0);
    if (tailScrollIdle_ == 0) tailScrollIdle_ = g_idle_add(finishTailScroll, this);
}

gboolean SessionsPage::finishTailScroll(gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    pSelf->tailScrollIdle_ = 0;
    GtkTextMark *pTail = gtk_text_buffer_get_mark(pSelf->pBuffer_, "tail");
    if (pTail != nullptr) {
        gtk_text_view_scroll_to_mark(pSelf->pLog_, pTail, 0.0, TRUE, 0.0, 1.0);
    }
    pSelf->selfScrolling_ = false;
    return G_SOURCE_REMOVE;
}

void SessionsPage::onLogClick(GtkGestureClick *pGesture, int presses, double x, double y,
                               gpointer data) {
    if (presses != 2) return;
    auto *pSelf = static_cast<SessionsPage *>(data);
    int bufferX = 0;
    int bufferY = 0;
    gtk_text_view_window_to_buffer_coords(pSelf->pLog_, GTK_TEXT_WINDOW_WIDGET,
                                           static_cast<int>(x), static_cast<int>(y),
                                           &bufferX, &bufferY);
    GtkTextIter at;
    gtk_text_view_get_iter_at_location(pSelf->pLog_, &at, bufferX, bufferY);
    GtkTextIter start = at;
    GtkTextIter end = at;
    gtk_text_iter_set_line_offset(&start, 0);
    if (!gtk_text_iter_ends_line(&end)) gtk_text_iter_forward_to_line_end(&end);
    gtk_text_buffer_select_range(pSelf->pBuffer_, &start, &end);
    // Claimed, or the view's own word selection runs straight after and replaces it.
    gtk_gesture_set_state(GTK_GESTURE(pGesture), GTK_EVENT_SEQUENCE_CLAIMED);
}

void SessionsPage::onLogPositionChanged(GtkAdjustment *pPosition, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    const LogScrollState now{gtk_adjustment_get_upper(pPosition),
                             gtk_adjustment_get_page_size(pPosition),
                             gtk_adjustment_get_value(pPosition)};
    // Our own scroll, carried out after we asked for it. Reading it back as the reader moving is
    // what stopped the log following its own tail. Still recorded, or the reader's next move would
    // be compared against where the view sat before this one and dismissed as the range changing.
    if (pSelf->selfScrolling_) {
        pSelf->lastLogScroll_ = now;
        return;
    }
    pSelf->readerScrolledAway_ =
        readerLeftLogTail(pSelf->lastLogScroll_, now, pSelf->readerScrolledAway_);
    pSelf->lastLogScroll_ = now;
}

void SessionsPage::onJumpToEnd(GtkButton *, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    pSelf->readerScrolledAway_ = false;
    pSelf->follow_.on = true;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pSelf->follow_.pButton), TRUE);
    pSelf->scrollToTail();
}

void SessionsPage::onFindStep(GtkButton *pButton, gpointer data) {
    auto *pSelf = static_cast<SessionsPage *>(data);
    const int step = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(pButton), "tuxblox-step"));
    if (step < 0 && pSelf->currentMatch_ == 0) {
        pSelf->currentMatch_ = 0;
    } else {
        pSelf->currentMatch_ = static_cast<size_t>(static_cast<int>(pSelf->currentMatch_) + step);
    }
    pSelf->applyFind();
}

} // namespace tuxblox
