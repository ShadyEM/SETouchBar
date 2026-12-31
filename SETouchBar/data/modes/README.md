# How a mode is described

Each file here is one of the modes that come with the app. Your own modes, and your changes
to these, are the same kind of file in `%APPDATA%\SETouchBar\modes` (**Customize...**,
then **Open folder**). Drop a file there to add a mode, or send one to a friend. The app shows
a change as soon as the file is saved. If there is a mistake in it, the app says on which line
and keeps showing the last version that worked.

A file with the name of a built-in mode, such as `fire.json`, replaces that mode. Delete the
file, or press **Reset to original**, to get the original back.

```json
{
  "name": "My mode",
  "icon": {
    "colors": { "r": "#ff0000", "w": "#ffffff" },
    "pixels": ["..rr..", ".rwwr.", "..rr.."]
  },
  "font": { "face": "Arial", "height": 30, "bold": true },
  "titleCase": true,
  "margin": 48,
  "background": [
    { "type": "box", "color": "#200040", "to": "#000000" },
    { "type": "twinkle", "count": 200 }
  ],
  "keys": [
    { "type": "box", "when": "idle", "color": "#303030", "radius": 10, "left": 4, "right": 4 },
    { "type": "box", "when": "held", "color": "key", "radius": 10, "left": 4, "right": 4 },
    { "type": "label", "color": "#ffffff", "music": 100 }
  ]
}
```

| | |
|---|---|
| `name` | Shown in the list, and on the bar when you flip to the mode |
| `icon` | 16 by 16 pixels, a letter for each, with `.` for clear |
| `font` | Any installed font, 8 to 56 pixels high. `"face": "pixel"` is the blocky built-in one |
| `titleCase` | `true` writes Esc rather than ESC |
| `margin` | Room for each key besides its text. `tightMargin` is the same for when many keys share the bar |
| `background` | Layers behind the keys, across the whole bar |
| `keys` | Layers drawn for every key |
| `front` | Layers over the keys, across the whole bar |
| `border` | Layers of the border around the screen, for someone who has that on. Without it, the border shows `background` and `front` |

**`windows`** is for **Dress Windows in this look too**. Everything in it is optional, and a mode
without it gets a version worked out from its icon, background and font.

```json
"windows": {
  "accent": "#c81ea0", "taskbar": "#1e0046", "dark": true, "pointer": "#00f0ff", "sound": "soft",
  "wallpaper": [ { "type": "sunset", "size": 26 }, { "type": "grid" } ]
}
```

| | |
|---|---|
| `accent` | Title bars and buttons |
| `taskbar` | The taskbar. With a light color it gets the light mode of Windows instead |
| `dark` | `true` for programs in dark mode |
| `wallpaper` | Layers, as in `background` |
| `rows` | How many pixels high the wallpaper is drawn, 60 to 4320, before it is enlarged to fill the screen. Default 360 |
| `moment` | Which frame of the animation to show |
| `emblem` | Height of the icon in the middle of the wallpaper, in percent. 0 for none |
| `pointer`, `pointerLine` | The mouse pointer and its edge. It is blocky if the font is |
| `sound` | `"bell"`, `"beep"` or `"soft"` |
| `pitch` | Of the sounds, 25 to 400. 100 is normal |
| `frame` | The windows of all programs, see below |

`frame` needs Windows 11 and is used when the app is set to give all windows the look's frame:

```json
"frame": { "corners": "square", "border": "#c0c0c0", "title": "#000080", "titleText": "#ffffff" }
```

| | |
|---|---|
| `corners` | `"square"`, `"small"` or `"round"`. Without it they are square if the font is `"pixel"`, and round if not |
| `border` | The thin line around each window. Default `accent` |
| `title` | The title bar of the active window. Default `accent` |
| `titleText` | Its text. Default black or white, whichever is readable |

Layers are drawn in order, so later ones cover earlier ones. The bar is 60 pixels high and
2170 wide, and `left`, `right`, `top` and `bottom` are gaps in those pixels. Anything you
leave out gets its default.

**Colors** are written `"#rrggbb"`. In `keys`, `"key"` is the color the key has of its own (Esc
is red, for example, and apps.ini can set others), and `"contrast"` is black or white,
whichever is readable on it. Where a table says *colors*, a list such as
`["#ff0000", "#00ff00"]` takes turns, usually from key to key.

**`when`** limits a layer in `keys` to some moments or keys. Several words, such as
`"first held"`, must all be true.

| Word | Meaning |
|---|---|
| `held`, `idle` | The key is pressed, or not |
| `active`, `calm` | The key is pressed, blinking after a tap or just appearing, or none of these |
| `first`, `rest` | The leftmost key, or any other |
| `last`, `not-last` | The rightmost key, or any other |

**`music`** is how much a layer follows what the computer is playing: 0 ignores it, 100 is
normal and 200 is twice as much. Each kind of layer does it in its own way: labels hop on the
beat, bars and flames rise with the notes, stripes flash, and anything with a `speed` hurries
along with the bass. Low notes are at the left of the bar and high notes at the right.

## Layers

### For keys and for the whole bar

**`box`**: A filled box: plain, a gradient, rounded or see-through

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#303030` | colors | Fill |
| `to` | none | color | Fades to this color at the bottom |
| `radius` | `0` | 0 to 30 | Roundness of the corners |
| `left` | `0` | 0 to 200 | Gap at the left |
| `right` | `0` | 0 to 200 | Gap at the right |
| `top` | `0` | 0 to 59 | Gap at the top |
| `bottom` | `0` | 0 to 59 | Gap at the bottom |
| `opacity` | `100` | 0 to 100 | 0 is invisible, 100 is solid |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`outline`**: A frame

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#ffffff` | colors | Line |
| `thickness` | `2` | 1 to 12 | Thickness of the line |
| `left` | `4` | 0 to 200 | Gap at the left |
| `right` | `4` | 0 to 200 | Gap at the right |
| `top` | `4` | 0 to 59 | Gap at the top |
| `bottom` | `4` | 0 to 59 | Gap at the bottom |
| `opacity` | `100` | 0 to 100 | 0 is invisible, 100 is solid |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`bevel`**: A raised edge; swap the colors for a pressed look

| Setting | Default | Range | |
|---|---|---|---|
| `light` | `#ffffff` | colors | Top and left |
| `dark` | `#404040` | colors | Bottom and right |
| `thickness` | `3` | 1 to 12 | Thickness of the edge |
| `left` | `2` | 0 to 200 | Gap at the left |
| `right` | `2` | 0 to 200 | Gap at the right |
| `top` | `4` | 0 to 59 | Gap at the top |
| `bottom` | `4` | 0 to 59 | Gap at the bottom |

**`scanlines`**: Fine lines, like an old screen

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#000000` | colors | Lines |
| `step` | `3` | 2 to 12 | Distance between lines |
| `left` | `0` | 0 to 200 | Gap at the left |
| `right` | `0` | 0 to 200 | Gap at the right |
| `top` | `0` | 0 to 59 | Gap at the top |
| `bottom` | `0` | 0 to 59 | Gap at the bottom |
| `opacity` | `43` | 0 to 100 | 0 is invisible, 100 is solid |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`equalizer`**: Bars that show the notes, low at the left and high at the right

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#00c878` | color | Bottom |
| `to` | `#ffff50` | color | Top |
| `width` | `12` | 2 to 100 | Width of a bar |
| `step` | `4` | 1 to 20 | Height of the blocks |
| `left` | `0` | 0 to 200 | Gap at the left |
| `right` | `0` | 0 to 200 | Gap at the right |
| `top` | `0` | 0 to 59 | Gap at the top |
| `bottom` | `0` | 0 to 59 | Gap at the bottom |
| `opacity` | `100` | 0 to 100 | 0 is invisible, 100 is solid |
| `music` | `100` | 0 to 200 | How much it follows the music, 0 for not at all |

### Only in `keys`

**`label`**: The key's text or icon

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#ffffff` | colors | Text |
| `to` | none | color | Fades to this color at the bottom |
| `glint` | none | color | A gleam that sweeps across |
| `down` | `0` | -30 to 30 | Moves it down, or up if negative |
| `left` | `12` | 0 to 200 | Gap at the left |
| `right` | `12` | 0 to 200 | Gap at the right |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`divider`**: A line at the right end of the key

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#606060` | colors | Line |
| `thickness` | `2` | 1 to 12 | Thickness of the line |
| `top` | `12` | 0 to 59 | Gap at the top |
| `bottom` | `12` | 0 to 59 | Gap at the bottom |
| `dotted` | `0` | 0 to 1 | 1 for dots |

**`slashes`**: Leaning rainbow stripes between keys

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#ff0000` `#ffff00` `#00ff00` `#00ffff` | colors | Stripes |
| `paper` | `#000000` | colors | The key itself |
| `thickness` | `12` | 4 to 20 | Thickness of a stripe |
| `inset` | `8` | 0 to 24 | Gap at the top and bottom |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`tape-border`**: A drifting border that races while the key is held

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#ff0000` `#ffff00` `#00ff00` `#00ffff` | colors | At rest |
| `loading` | `#ffff00` `#0000ff` | colors | While held |
| `thickness` | `8` | 2 to 20 | Thickness of the border |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`analyzer`**: Bars that follow the sound

| Setting | Default | Range | |
|---|---|---|---|
| `low` | `#00c800` | color | Bottom |
| `middle` | `#e6dc00` | color | Middle |
| `high` | `#f01e00` | color | Top |
| `left` | `4` | 0 to 200 | Gap at the left |
| `right` | `4` | 0 to 200 | Gap at the right |
| `top` | `6` | 0 to 59 | Gap at the top |
| `bottom` | `6` | 0 to 59 | Gap at the bottom |
| `opacity` | `51` | 0 to 100 | 0 is invisible, 100 is solid |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `100` | 0 to 200 | How much it follows the music, 0 for not at all |

**`flower`**: A flower with a color going around

| Setting | Default | Range | |
|---|---|---|---|
| `petals` | `#00c828` | colors | Petals |
| `turning` | `#ff281e` | colors | The petal going around |
| `center` | `#ffe100` | colors | Middle |
| `left` | `26` | 0 to 200 | Gap at the left |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`buddy`**: A little person, bobbing

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#46b432` `#3c82e6` | colors | Taking turns along the keys |
| `left` | `27` | 0 to 200 | Gap at the left |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`cursor`**: A blinking block after the text

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#ffffff` | colors | Block |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`underline`**: A line that visits each key

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#ffffff` | colors | Line |
| `top` | `46` | 0 to 57 | Gap at the top |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`focus`**: Dotted lines at the top and bottom

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#000000` | colors | Dots |
| `left` | `10` | 0 to 200 | Gap at the left |
| `right` | `10` | 0 to 200 | Gap at the right |
| `top` | `12` | 0 to 59 | Gap at the top |
| `bottom` | `12` | 0 to 59 | Gap at the bottom |

**`shine`**: Light that sweeps across

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#ffffff` | colors | Light |
| `width` | `60` | 10 to 300 | Width of the light |
| `left` | `10` | 0 to 200 | Gap at the left |
| `right` | `10` | 0 to 200 | Gap at the right |
| `top` | `8` | 0 to 59 | Gap at the top |
| `bottom` | `8` | 0 to 59 | Gap at the bottom |
| `opacity` | `27` | 0 to 100 | 0 is invisible, 100 is solid |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`ants`**: Marching dashes that visit each key

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#000000` | colors | Dashes |
| `left` | `18` | 0 to 200 | Gap at the left |
| `right` | `18` | 0 to 200 | Gap at the right |
| `top` | `12` | 0 to 59 | Gap at the top |
| `bottom` | `12` | 0 to 59 | Gap at the bottom |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

### Only in `background` and `front`

**`meadow`**: Green hills under a blue sky

| Setting | Default | Range | |
|---|---|---|---|
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |

**`loading`**: Bands rolling by, like a border while a tape loads

| Setting | Default | Range | |
|---|---|---|---|
| `tone` | `#ff0000` `#00ffff` | colors | During the tone at the start |
| `data` | `#0000ff` `#ffff00` | colors | After that |
| `size` | `30` | 5 to 200 | Height of a band during the tone |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`maze`**: A maze with gems in it

| Setting | Default | Range | |
|---|---|---|---|
| `wall` | `#283cff` | color | Walls |
| `gems` | `#ffe678` | color | Gems |
| `size` | `20` | 8 to 60 | Width of a path |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`drift`**: Soft light drifting by

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#ffffff` | color | Light |
| `opacity` | `35` | 0 to 100 | 0 is invisible, 100 is solid |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`raster-bars`**: Stripes rolling down

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#68372b` `#6f4f25` `#b8c76f` `#9ad284` `#70a4b2` `#6f3d86` | colors | Stripes |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`copper-bars`**: Glowing bars that swing up and down

| Setting | Default | Range | |
|---|---|---|---|
| `count` | `3` | 1 to 8 | How many |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`ball`**: A bouncing checkered ball

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#ffffff` `#e61414` | colors | Checks |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`progress`**: Blocks running along the edges

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#0000a0` | color | Blocks |
| `thickness` | `3` | 1 to 20 | Thickness |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`checker`**: A fine checkerboard

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#ffffff` `#000000` | colors | Squares |
| `size` | `2` | 1 to 30 | Size of a square |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`diagonals`**: Moving diagonal stripes

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#55ffff` `#ff55ff` | colors | Stripes |
| `size` | `8` | 1 to 60 | Width of a stripe |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`hills`**: Hills going by

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#8bac0f` | color | Hills |
| `height` | `44` | 4 to 60 | Height |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`clouds`**: Clouds going by

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#ffffff` | color | Clouds |
| `opacity` | `35` | 0 to 100 | 0 is invisible, 100 is solid |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`ground`**: Ground going by

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#0f380f` | color | Ground |
| `marks` | `#306230` | color | Marks |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`beam`**: A glow that rolls down the screen

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#1a0d00` | color | Background |
| `beam` | `#6e3e00` | color | Glow |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`mosaic`**: Flickering blocks at the top and bottom

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#ff0000` `#00ff00` `#ffff00` `#0000ff` `#ff00ff` `#00ffff` | colors | Blocks |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`code-rain`**: Falling symbols

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#00e63c` | color | Symbols |
| `head` | `#c8ffc8` | color | The first of each column |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`sunset`**: Suns on the horizon

| Setting | Default | Range | |
|---|---|---|---|
| `sky` | `#1e0046` | color | Top of the sky |
| `glow` | `#ff4682` | color | The horizon |
| `sun` | `#ffe650` | color | Top of the sun |
| `sunset` | `#ff3c8c` | color | Bottom of the sun |
| `size` | `34` | 5 to 80 | Size of the sun |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`grid`**: A floor of lines rushing closer

| Setting | Default | Range | |
|---|---|---|---|
| `floor` | `#140032` | color | Floor |
| `across` | `#00e6ff` | color | Lines across |
| `along` | `#c800dc` | color | Lines ahead |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`chase`**: A robot collecting gems, with beetles after it

| Setting | Default | Range | |
|---|---|---|---|
| `runner` | `#28dcc8` | color | The robot in front |
| `chasers` | `#ff7828` `#c85aff` `#b4e632` | colors | The beetles |
| `gems` | `#ffe678` | color | Gems |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`twinkle`**: Twinkling stars

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#ffffff` | color | Stars |
| `count` | `160` | 1 to 1000 | How many |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`saucers`**: Flying saucers and a small rocket

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#ff00ff` `#00ffff` | colors | Rows |
| `ship` | `#00ff00` | color | Ship |
| `shot` | `#ffff00` | color | Shot |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`falling-blocks`**: Puzzle pieces falling

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#00f0f0` `#f0f000` `#aa00f0` `#f0a000` `#1e3cf0` `#00e600` `#f00000` | colors | Pieces |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`snakes`**: Snakes going around the edge

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#223014` | color | Snakes |
| `count` | `3` | 1 to 10 | How many |
| `length` | `34` | 2 to 120 | Length |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`fire`**: Flames that rise with the sound

| Setting | Default | Range | |
|---|---|---|---|
| `smoke` | `#000000` | color | Above the flames |
| `ember` | `#be1400` | color | Outer flames |
| `flame` | `#ffaa00` | color | Flames |
| `core` | `#ffffc8` | color | Hottest |
| `height` | `25` | -60 to 100 | Height of the flames |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `100` | 0 to 200 | How much it follows the music, 0 for not at all |

**`plasma`**: Flowing rainbow colors

| Setting | Default | Range | |
|---|---|---|---|
| `detail` | `100` | 10 to 400 | Fineness |
| `opacity` | `100` | 0 to 100 | 0 is invisible, 100 is solid |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`warp`**: Stars rushing past

| Setting | Default | Range | |
|---|---|---|---|
| `far` | `#5a5aa0` | color | Far away |
| `near` | `#ffffff` | color | Close |
| `count` | `260` | 1 to 1000 | How many |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`lava`**: Blobs rising and sinking

| Setting | Default | Range | |
|---|---|---|---|
| `top` | `#3c005a` | color | Liquid at the top |
| `bottom` | `#82005a` | color | Liquid at the bottom |
| `edge` | `#ff3c14` | color | Edge of a blob |
| `core` | `#ffd23c` | color | Middle of a blob |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`fighters`**: Pairs of fighters trading blows

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#ff7828` `#28c8b4` | colors | Fighters |
| `spark` | `#fff0a0` | color | Where a blow lands |
| `spacing` | `270` | 90 to 1100 | Distance between pairs |
| `bottom` | `2` | 0 to 20 | Gap at the bottom |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`health-bars`**: Two bars that run down, round after round

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#50dc3c` | color | What is left |
| `low` | `#ff5028` | color | Blinks when nearly empty |
| `lost` | `#501428` | color | What is gone |
| `frame` | `#ffffff` | color | Frame |
| `thickness` | `6` | 2 to 30 | Thickness |
| `top` | `3` | 2 to 50 | Gap at the top |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`energy`**: Balls of energy that fly in and collide

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#a050ff` `#ffb428` | colors | From the left and the right |
| `size` | `14` | 3 to 28 | Size of a ball |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`lightning`**: Lightning now and then

| Setting | Default | Range | |
|---|---|---|---|
| `color` | `#78dcd2` | color | Lightning |
| `count` | `5` | 1 to 30 | How many bolts |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |

**`embers`**: Sparks drifting up

| Setting | Default | Range | |
|---|---|---|---|
| `colors` | `#ff8c32` `#ffd278` | colors | Sparks |
| `count` | `120` | 1 to 1000 | How many |
| `speed` | `100` | 0 to 400 | 100 is normal, 0 stands still |
| `music` | `0` | 0 to 200 | How much it follows the music, 0 for not at all |
