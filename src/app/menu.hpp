#pragma once

#include "config/settings.hpp"

namespace gd {

// The F1 menu: where its cursor is and what each command does to the settings. Drawing it is
// menu_view's job.
class Menu {
public:
    enum class Tab { General, Controls, Video, Sound, Mods };
    static constexpr int kTabs = 5;
    enum class Command { Up, Down, Left, Right, Accept, Back, NextTab, PreviousTab };
    enum class Action { None, Close, Title, Quit, Changed, Save, Load };

    // Rows of the General tab.
    enum GeneralRow { kResume, kSave, kLoad, kSlot, kAutosave, kTitle, kQuit };
    // Rows of the Controls tab: the buttons, the shortcuts, the vibration, then the way back to
    // the defaults.
    static constexpr int kRumbleRow = kButtonCount + kShortcuts;
    static constexpr int kResetRow = kRumbleRow + 1;
    // Columns of a filter's row in the Mods tab.
    enum ModColumn { kSwitch, kEarlier, kLater, kOptions };
    // Whether a filter's row has this column: an arrow is there only for a way it can go.
    [[nodiscard]] static bool column_shown(const retrofx::Chain &chain, int row, int column);

    void open();
    void close() { open_ = false; }
    [[nodiscard]] bool is_open() const { return open_; }

    [[nodiscard]] Action handle(Command command, Settings &settings);
    // For the mouse: show a tab; put the cursor on a row (and a column, where rows have them).
    void show(Tab tab);
    void point(int row, int column);

    // Waiting for the key or gamepad button to give to the row's button.
    [[nodiscard]] bool waiting() const { return waiting_; }
    [[nodiscard]] bool waiting_for_pad() const { return waiting_ && column_ == 1; }
    // What was pressed: a button that had it takes the old one of this row.
    [[nodiscard]] Action assign(int code, Settings &settings);
    void cancel() { waiting_ = false; }

    [[nodiscard]] Tab tab() const { return tab_; }
    [[nodiscard]] int row() const { return row_; } // -1: on the tabs.
    // In Controls 0 is the keyboard and 1 the gamepad; in Mods, a ModColumn.
    [[nodiscard]] int column() const { return column_; }
    [[nodiscard]] int rows() const;
    // The place in the chain of the filter whose options are shown; -1: the list of filters.
    // Its rows are the parameters, then the defaults, then the way back. In both, the last row
    // of Mods switches the see-through menu.
    [[nodiscard]] int editing() const { return editing_; }

private:
    [[nodiscard]] Action change(int by, Settings &settings) const;
    [[nodiscard]] Action mods(Command command, Settings &settings);
    void leave_options();

    bool open_ = false;
    bool waiting_ = false;
    Tab tab_ = Tab::General;
    int row_ = 0;
    int column_ = 0;
    int editing_ = -1;
    int parameters_ = 0; // Of the filter being edited.
};

} // namespace gd
