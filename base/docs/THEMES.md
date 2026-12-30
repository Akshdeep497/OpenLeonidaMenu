# Your own themes

You can give the menu your own colours, shapes and picture at the top. You need no programming for it: a theme is a
folder with up to two files, which you copy to the console.

```
/data/openleonida/themes/
  Sunset beach/
    theme.toml     the colours and the rest of the look
    header.png     the picture at the top
```

The name of the folder is the name of the theme in the menu. Either file may be missing: without a picture, you see the
one of the first theme of the menu.

## Make one

1. Connect to the console with FTP, as you do for other files.
2. Open `/data/openleonida/themes/`. The menu makes this folder when it starts. In another menu that was made from this
   one, `openleonida` has another name.
3. Make a folder in it, such as `Sunset beach`, and put your files there.
4. Send the menu to the console again. It looks for themes only when it starts, but the game can stay open.
5. In the menu, go to *Settings > Theme*. Your themes come after the built-in ones. With D-pad Left you get to them faster.

## theme.toml

This is a text file, with one thing on each line. The themes of the menu itself are such folders too, in
[`menu/themes/`](../../menu/themes): copy one of them, or this example, and change what you like:

```toml
# Sunset beach, my first theme

title_bar = "#4A1030"
title = "#FFF0E0"

# The selected row runs from the left colour to the right one
selected_row_left = "#FFE3C8"
selected_row_right = "#FFC9A8"
selected_row_edge = "#FF7A3C"
selected_text = "#2A0F18"
selected_values = "#A03010"
selected_controls = "#C2451F"
selected_row_shape = "rounded"

# The other rows
background = "#1C0C12"
options = "#FFF0E0"
values = "#FFD080"
controls = "#FF7A3C"
icons = "#FFB040"
headings = "#FFB040"
disabled = "#A08890"

# How much you can see of the game: 100 is nothing
background_opacity = 90

# 0 for sharp corners, 40 for very round ones
corner_radius = 16
control_shape = "round"

# How high the picture is
header_height = 190

# A thin edge around the menu
border = "#FF7A3C"
border_width = 2

title_font = "headline"
option_font = "condensed"
```

- This is [TOML](https://toml.io), so many editors show you mistakes in it. A theme needs only the kinds of lines above.
- Colours and words are in quotes, and numbers are not.
- Colours are written as on web pages: `#` and six digits. Search the web for "colour picker" to find yours.
- Every line may be missing. Then that part looks as in the first theme of the menu.
- What comes after a `#` outside of quotes is a note for yourself.

### Colours

| Name | What gets it |
|---|---|
| `title_bar`, `title` | the bar with the name of the page, and its text |
| `selected_row_left`, `selected_row_right` | the bar of the row you are on, from one side to the other |
| `selected_row_edge` | the short edge at its left end, when its shape is `full` |
| `selected_text`, `selected_values`, `selected_controls` | what is on it |
| `background` | behind the rows |
| `options`, `values` | the names of the rows, and their values and arrows |
| `controls` | switches, sliders and the scroll bar |
| `icons` | the icons that have no colour of their own |
| `headings`, `heading_lines` | the headings between rows, and the lines beside them |
| `disabled` | rows you cannot use now, and other quiet texts |
| `button_bar`, `button_text` | the line that tells what the buttons do |
| `explanation`, `explanation_text` | the box under the menu that explains the row, and its text |
| `messages` | what the menu tells you after an action; its text is black or white by itself |
| `border` | the edge of the menu and the inner lines |

### Shapes and fonts

| Name | Value |
|---|---|
| `header_height` | 70 to 300, such as 95 for a low header or 190 for a high one |
| `background_opacity` | 0 to 100 |
| `corner_radius` | 0 to 40 |
| `border_width` | 0 to 8, the edge around the menu |
| `inner_line_width` | 0 to 8, the lines under the header and above the button hints |
| `selected_row_shape` | `full`, `rounded` or `pill` |
| `control_shape` | `straight` or `round` |
| `title_font`, `option_font` | `condensed`, `regular`, `bold`, `sans`, `sans_bold`, `book`, `machine`, `headline` or `handwriting` |

What you change yourself in *Settings > Colours & fonts* and *Settings > Layout* comes before the theme. To see all of a
theme, use *Reset colours and fonts* and *Reset layout* there.

## The picture

The best size for `header.png` depends on `header_height`: 806 × 109 pixels for 95, and 806 × 218 for 190. Write the
height into your theme, or it is that of the first theme.

- Another size works too. The picture is made larger or smaller until it fills its place, and what is too wide or too high
  is cut off on both sides. So keep the important things in the middle.
- Save it as a normal PNG: 8 bits per colour, RGB or RGBA, or with 256 colours, and not interlaced. A JPG does not work,
  not even with another name.
- Where the picture is transparent, you see the background colour of the theme.
- 4 million pixels, 4096 pixels on one side and 8 MB are the most.

Only use pictures that you may use, above all when you give your theme to others.

## When it does not work

Look into `/data/openleonida/loader.log`. The lines with `themes:` say what was found and what is wrong, such as:

```
themes: Sunset beach/theme.toml, line 4: "red" is not a colour like #E8705A
themes: Sunset beach/header.png is not used: save it without interlacing
```

| What you see | Why |
|---|---|
| Your theme is not in the list | The menu has to be sent again after you copy a theme. The folder has to be in `themes`, not in another folder there. Only the first 16 are used, in the order of the alphabet, and a name may have 63 letters at most. |
| `Sunset beach (missing)` | You chose this theme, but its folder is gone or has another name. The menu looks as with its first theme until the folder is back or you choose another one. |
| The picture of the menu instead of yours | The log says what is wrong with the file. |
| The new picture does not show | Choose another theme and then yours again, or send the menu again. |

A bad file cannot harm the game: the menu leaves out what it cannot use.
