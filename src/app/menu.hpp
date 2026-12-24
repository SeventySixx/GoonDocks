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
    enum class Action { None, Close, Title, Quit, Changed };

    // Rows of the Controls tab: the buttons, then the way back to the defaults.
    static constexpr int kResetRow = kButtonCount;

    void open();
    void close() { open_ = false; }
    [[nodiscard]] bool is_open() const { return open_; }

    [[nodiscard]] Action handle(Command command, Settings &settings);
    // For the mouse: show a tab; put the cursor on a row (and a column of Controls).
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
    [[nodiscard]] int column() const { return column_; } // 0 keyboard, 1 gamepad.
    [[nodiscard]] static int rows(Tab tab);

private:
    [[nodiscard]] Action change(int by, Settings &settings) const;

    bool open_ = false;
    bool waiting_ = false;
    Tab tab_ = Tab::General;
    int row_ = 0;
    int column_ = 0;
};

} // namespace gd
