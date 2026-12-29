# Your own themes

You can give the menu your own colours, your own picture at the top and your own picture at the bottom. You need no
programming for it: a theme is a folder with up to three files, which you copy to the console.

```
/data/openleonida/themes/
  Sunset/
    theme.ini      the colours and the rest of the look
    header.png     the picture at the top
    footer.png     the picture at the bottom
```

The name of the folder is the name of the theme in the menu. Each of the three files may be missing: without a picture,
you see the one of the menu.

## Make one

1. Connect to the console with FTP, as you do for other files.
2. Open `/data/openleonida/themes/`. The menu makes this folder when it starts. In another menu that was made from this
   one, `openleonida` has another name.
3. Make a folder in it, such as `Sunset`, and put your files there.
4. Send the menu to the console again. It looks for themes only when it starts, but the game can stay open.
5. In the menu, go to *Settings > Theme*. Your themes come after the others. With D-pad Left you get to them faster.

## theme.ini

This is a text file, with one thing on each line. Copy this example and change what you like:

```ini
# Sunset, my first theme

# The two main colours. Bars and controls run from the left one to the right one.
left = #FF7A3C
right = #4A1030

# Behind the rows, and all texts
background = #14080C
text = #FFF0E0

# A colour for one part only
Selected row, left = #FFB040
Values = #FFD080
Icons = #FFB040

# How much you can see of the game: 100 is nothing
Bar opacity = 50
Background opacity = 60

# 0 for sharp corners, 40 for very round ones
Corner radius = 0

Title font = Headline
Option font = Condensed
```

- Colours are written as on web pages: `#` and six digits. Search the web for "colour picker" to find yours.
- Every line may be missing. Then that part looks as in the first theme of the menu.
- A line that starts with `#` is a note for yourself.
- Capital letters do not matter.

| Key | Value |
|---|---|
| `left`, `right` | the two main colours |
| `text` | the colour of all texts |
| `Title bar, left` and `Title bar, right` | the bar with the name of the page |
| `Selected row, left` and `Selected row, right` | the bar of the row you are on |
| `Controls, left` and `Controls, right` | switches, sliders and the scroll bar |
| `Background` | behind the rows |
| `Titles`, `Headings`, `Options`, `Values` | the colour of these texts |
| `Icons` | the icons that have no colour of their own |
| `Bar opacity`, `Background opacity` | 0 to 100 |
| `Corner radius` | 0 to 40 |
| `Title font`, `Option font` | `Condensed`, `Regular`, `Bold`, `Sans`, `Sans bold`, `Book`, `Machine`, `Headline` or `Handwriting` |

What you change yourself in *Settings > Colours & Fonts* and *Settings > Layout* comes before the theme. To see all of a
theme, use *Reset colours and fonts* there, and set *Corner radius* back with Square.

## The pictures

| File | Best size |
|---|---|
| `header.png` | 806 × 218 pixels |
| `footer.png` | 806 × 76 pixels |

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
themes: Sunset/theme.ini, line 4: "red" is not a colour like #E8705A
themes: Sunset/header.png is not used: save it without interlacing
```

| What you see | Why |
|---|---|
| Your theme is not in the list | The menu has to be sent again after you copy a theme. The folder has to be in `themes`, not in another folder there. Only the first 16 are used, in the order of the alphabet, and a name may have 63 letters at most. |
| `Sunset (missing)` | You chose this theme, but its folder is gone or has another name. The menu looks as with its first theme until the folder is back or you choose another one. |
| The picture of the menu instead of yours | The log says what is wrong with the file. |
| The new picture does not show | Choose another theme and then yours again, or send the menu again. |

A bad file cannot harm the game: the menu leaves out what it cannot use.
