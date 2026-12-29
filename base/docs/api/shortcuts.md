# Rows at hand

`shortcuts.hpp`, `quick_wheel.hpp`

**Triangle** on a row opens the page "Add to", where the player puts it somewhere else too, and takes it off again:

| | What it is | Feature | Page |
|---|---|---|---|
| Quick access | One page with rows from anywhere, which work there as in their own place | `quickAccessFeature` | `quickAccessPage` |
| Hotkey | **R3 + R1** held, and one more button, while the menu is closed | `hotkeysFeature` | `hotkeysPage` |
| [Quick wheel](quick-wheel.md) | A ring with five pages of eight rows | `quickWheelFeature` | `quickWheelPage` |
| Pin to top | The row comes first on its own page | `pinsFeature` | |

A menu has those whose features it lists. "Add to" leaves out the others:

```cpp
constexpr Item items[] = {
    Submenu("Quick access", quickAccessPage),
    Submenu("Hotkeys", hotkeysPage),
    Submenu("Quick wheel", quickWheelPage),
};

const Page firstPage = {.title = "Main Menu", .items = items};

const Feature *const features[] = {&quickAccessFeature, &hotkeysFeature, &quickWheelFeature, &pinsFeature};
```

## What can be added

| Row | Quick access, pins | Hotkey, wheel |
|---|---|---|
| `Toggle`, `Action`, `Choice`, `Submenu`, or any row with `onConfirm` | yes | yes |
| `Number`, `Decimal` | yes | no |
| `Info` and headings | no | no |

The page needs the same rows each time. One without `opened` has them. One with it says so:

- `.hasFixedRows = true` when `opened` only looks up values
- `.keepsRows = true` when it fills the page, such as from a catalog

Without either, as for people nearby, the player is told that its rows cannot be added.

## A row for what is chosen now

Some rows use what is chosen on their page, such as "Wear outfit" for the outfit of the slot above it. On the wheel it
would wear another one whenever the player chooses another slot. Give each slot a row of its own, on a page with
`hasFixedRows`, and tell with `addedAs` which one the player gets:

```cpp
int32_t slot;

void writeSlotRow(TextWriter &out) {
    out.append("all_outfits/slot_", slot);
}

const Item wearItem = Action("Wear outfit", [] { showHelp("Dressed."); }).addedAs(writeSlotRow);
```

The label of a row on such a page may change, such as when the player names the slot. The wheel and the others show the
new one. Whoever added "Wear outfit" itself before keeps it, and can still take it off.

## How a row is found again

By the names of the rows that lead to it, such as `self_menu/god_mode`. [Other programs](../HTTP_API.md#how-rows-are-found)
use the same ones. A row that got another label or moved to another page is gone, unless it keeps its name with
`Item::id`. The menu takes such a row off everything when it starts, and the player can add it again.

## Starting with some rows

Call these from the `init` of a feature of yours:

```cpp
void init() {
    constexpr const char *rows[] = {"self_menu/god_mode", "self_menu/full_heal"};
    startQuickAccessWith(rows); /* only the first time, so that rows the player took off stay away */
    offerHotkey(buttons::padUp, "self_menu/god_mode"); /* only when the button is free */
}
```

## Which buttons go first

While R3 and R1 are both held, neither the menu nor the wheel opens, so a hotkey may use the same direction button as
they do. The game and your features do not see a button that has a hotkey during that time.
