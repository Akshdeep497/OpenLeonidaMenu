# The screen

`overlay.hpp`, `game.hpp`, `feedback.hpp`, `theme.hpp`, `gfx.hpp`

## A message

`showHelp` shows a text at once: at the menu, or where that would be while it is closed. It takes the place of the last
one.

A text with the game's codes, such as `~b~` (blue), `~s~` (normal) and `~n~` (new line), goes to the game's own help box
instead. That shows one text after the other, so it can take a while. `showHelp` returns false while the text cannot be
shown.

## The answer to a press

A row lights up when the player presses it. A circle turns on it, at least for a moment, and longer while a person, a
vehicle, an object, clothes or a teleport is on its way. Then it has a check mark, which fades. A row that is disabled shakes and says why. All of that comes by itself.

What the menu cannot know is that something went wrong. Say so with `showProblem` instead of `showHelp`:

```cpp
void repair() {
    const Vehicle vehicle = Player::current().vehicle();
    if (!vehicle) {
        showProblem("Sit in a vehicle first.");
        return;
    }
    vehicle.repair();
}
```

`showHelp` is for the other messages, and the row still has its check mark. For other work that takes some frames, call
`showWorking()` in each of them, and the circle stays until you stop.

For something that cannot be undone, let the first press only ask. The row then says "Press again" for five seconds:

```cpp
int32_t savedCars;
SecondPress really;

void deleteAll() {
    if (really.confirms("Delete all of your saved cars?")) {
        savedCars = 0;
    }
}
```

## Text on the screen

`showOverlayText` shows a line for one frame, so call it from `frame`:

```cpp
bool showSpeed;

void drawSpeed() {
    constexpr TextBox box = {.x = 1620.0F, .y = 1900.0F, .width = 600.0F, .height = 80.0F, .align = Align::Center};
    const Vehicle vehicle = Player::current().vehicle();
    if (!showSpeed || !vehicle) {
        return;
    }
    char number[16];
    TextWriter(number).append(static_cast<int32_t>(vehicle.speed() * 3.6F));
    const TextSpan spans[] = {
        {.text = number, .size = 60, .color = 0xFFFFFF},
        {.text = " km/h", .size = 30, .color = 0xB4B4B4},
    };
    showOverlayText(box, spans);
}

const Feature speedFeature = {.frame = drawSpeed};
```

Positions are on a stage of 3840 by 2160, on any TV. There is room for 16 lines.

## The look of the menu

`config` in `theme.hpp` is the look of the menu, which of its parts are shown, and the buttons that open it. Change it at
any time: the menu follows, and saves it.

```cpp
constexpr Item items[] = {
    Number("Size", config.theme.scale, layout::scale, "%"),
    Toggle("Pictures", config.theme.showsPictures),
    Action("Normal size and position", resetLayout),
};
```

## Drawing in the HUD

`gfx.hpp` makes shapes, texts and images in the HUD, and opens the ones of the game. It is not part of `ol.hpp`, because
it only works in a feature's `render` and `hudGone`. Read the rules in [RENDERING.md](../RENDERING.md) first.
