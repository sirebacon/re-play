# Make your own story pack

A story pack changes who is in an imported Resident Evil game and what they say and write. You need a text editor
(Notepad is fine) and Resident Evil 2 imported from your own disc. Characters can also come from Resident Evil 1 and 3
if you have imported those. Your discs and saves are never changed, and you can turn a pack off at any time.

Everything below is in **F1 > Play imported games > Your story packs**.

## 1. Your first pack

1. Choose **Open the packs folder**. A folder called `re_story` opens. If it doesn't, it is beside the `import` folder in
   the game's settings folder.
2. Make a new folder in it, for example `my_first_pack`.
3. In that folder, make a text file called `pack.txt` with this in it:

```ini
format = 1
game = re2
name = My first pack
author = Me

; The owner of the gun shop is now Barry
[person kendo]
look = re1:barry
```

4. Save it. If your editor asks for an encoding, choose **UTF-8**.
5. In the game, choose **Check the packs**. It should say "no mistakes".
6. Start Resident Evil 2 and go into the gun shop. Barry is waiting there. If you don't have Resident Evil 1, use
   `look = re2:marvin`.

The first two lines are always the same. `name` and `author` are shown in the menu. A line starting with `;` is a note to
yourself.

## 2. Find what you want to change

Choose **Write the lists of names**. The game stops for a few seconds and writes `names_re2.txt` in `re_story`, and one
for each other Resident Evil game you imported. Open it and search for a room, a name or some words from the game. It
looks like this:

```
==== room 1-01 Kendo Gun Shop, leon
[person kendo]  ; Kendo, re2:enemy/em48, placed 2 times
[text 1-01/13]  ; (what the message says)
[voice leon/1/0]  ; script 5, ...
```

Copy the part in brackets into your pack. The people you can use for `look` are near the end, under **looks**.

These lists contain the game's own text. Keep them to yourself: don't share them or put them in your pack.

## 3. What you can change

### A person

```ini
format = 1
game = re2

[person chief_irons]
look = re1:wesker
```

Everyone with that name changes, in every room. They still move, act and fight as the original did. A gun the original
holds is often part of their body, so the new person may aim with empty hands. Some people are in
the game twice, for example `chief_irons` and `chief_irons_2`. Change both.

### A message

```ini
format = 1
game = re2

[text 1-01/13]
say = Somebody has already been through these.
```

At most 199 characters. Use plain letters only: accents and curly quotes show wrong here. If the game asks a question,
your words are asked and the answers stay the same.

### A spoken line

```ini
format = 1
game = re2

[voice both/1/0]
play = off
subtitle = Barry: Hold it!
```

`both` means whether you play as Leon or as Claire. Use `leon` or `claire` for only one of them.

- `play = off` silences the line. The scene still takes its time.
- `play = hold_it.wav` plays your own recording. Put the WAV file in your pack's folder. Stay close to the length of the
  original, as some scenes don't wait. Two minutes is the most.
- `subtitle` shows words while the line plays. With only a `subtitle`, the original voice stays.
  In Resident Evil 2 they are in the game's own letters. It has no accented ones: a subtitle with those is in the plain font.

### How long a line takes

```ini
format = 1
game = re2

[voice both/1/0]
play = off
subtitle = Barry: Hold it! Hands where I can see them, and don't come any closer.
time = read
```

- `time = read` keeps the scene waiting until the words can be read: a second and a third, and one more for every 15
  letters. A voice that is longer than that still plays to its end.
- `time = 4.5` is a time of your own in seconds, at most 120. With `play = off` the line takes just that long, so it can
  be shorter than the original too. A voice or recording that is still playing is never cut.
- Without `time`, a line takes as long as its voice or recording.
- Some scenes go on at a set time and don't wait for any line. Nobody moves for longer either: people may stand still
  until a long line ends. Use it where a line needs it, and try it in the game.

### Different words for each scenario

```ini
format = 1
game = re2

[voice leon/1/3]
scenario = a
play = off
subtitle = Kendo: Stay where you are!

[voice leon/1/3]
scenario = b
play = off
subtitle = Kendo: Another one? Come in, quick.

[text 1-01/13]
player = claire
scenario = b
say = Leon has already been through these.
```

- `scenario = a` or `scenario = b` keeps a message or spoken line to that scenario. Without it, it is used in both.
- `player = leon` or `player = claire` does the same for a message. A spoken line has the player in its name already.
- The same line can be there several times. The one that says most about who is playing and where is used. The 4th
  Survivor is neither A nor B, so it only gets the ones without `scenario`.

### A note or a file

```ini
format = 1
game = re2

[note memoto_leon]
title = Barry's Memo
page = To whoever reads this,
line =
line = The gun shop is still standing, and so am I.
page = Don't wait for me.
```

`page` starts a new page and `line` goes on under it. An empty `line` leaves a gap. A page holds 12 lines and 600
characters. Your pages replace all of the old ones. With only a `title`, the old pages stay.

### The picture at the end

```ini
format = 1
game = re2

[ending leon]
scenario = a
picture = aya_leon_a.png
```

The picture behind the results when a scenario is finished. Use `[ending leon]`, `[ending claire]` or `[ending both]`, with
`scenario = a` or `b` for one of their two.

- A PNG file in your pack's folder, at most 4096 x 4096. 1920 x 1080 is a good size.
- Widescreen (16:9) or 4:3 both work. A widescreen picture fills a widescreen window; in a 4:3 window its sides are cut.
  A 4:3 picture is never cut, and has black bars beside it in a widescreen window.
- The results are written over the middle 4:3 part, on most of its height. Keep faces near the edges of that part or
  outside it, and the picture dark enough for light letters.
- Draw your own: don't share a picture taken or repainted from a game.

## 4. Try it without restarting

After saving your file, choose **Read story packs again**. New looks show at once. New words show the next time that
line comes up.

To get to a room quickly, use **Stage**, **Room** and **Go to that room** in **F1 > Play imported games > Testing**. For room 1-01, that is
stage 1 and room 1. In the list, the letters A to F in a room number are 10 to 15: room 1-0E is room 14.

## 5. When something is wrong

A mistake never breaks the game: that one change is left out and the original shows. **First mistake** gives the file and
line. **Check the packs** also writes all of them to `check.txt` in `re_story`.

| It says | What to do |
|---|---|
| there is no .txt file right in this folder | The pack is one folder too deep. Move `pack.txt` up |
| a pack's files go in a folder of their own | Make a folder in `re_story` and move the file into it |
| re2 has no person called ... | Copy the name from `names_re2.txt` |
| re1 isn't imported | Import that game first, or use someone from another one |
| ... can't look like ... | That body is built differently. Choose someone from the **looks** list |
| message ... is empty on your disc | It belongs to a spoken line. Put your words in that `[voice]` as `subtitle` |
| pack ... changes this too, and wins | Two packs change the same thing. Turn one off, or rename the folders: the later name wins |
| this file is saved as UTF-16 | Save it again and choose UTF-8 |
| there is no such file in the pack's folder | Check the recording's name, and that it is beside `pack.txt` |

## 6. Write with others, in a spreadsheet

People who don't want to touch `pack.txt` can write in a spreadsheet. Two tools do it, and both need Python 3 and
nothing else.

First make the blank workbooks from your list of names (part 2), into a folder of your own:

```
python3 list_to_sheets.py "<your re_story folder>/names_re2.txt" --out "<a folder of your own>"
```

It makes one workbook for each player, `RE2 Leon.xlsx` and `RE2 Claire.xlsx`. Each has a sheet of spoken lines and a
sheet of messages, a row for each, with the original words beside it where the disc has them, and yellow columns for
the new words in A and in B. The US discs have no words for most spoken lines: those rows say to listen in the game.
The workbooks hold the game's own text, like the list, so keep them to yourself. A workbook that is already there is
never written over.

Then `tools/story/sheet_to_pack.py` turns the filled-in workbooks into a pack, with only your new words in it:

```
python3 sheet_to_pack.py "Leon A.xlsx" "Claire B.xlsx" --name "Our script" --author "Us" --out "<your re_story folder>"
```

- Each writer can fill in a copy of their own; empty cells keep the original. If two wrote the same line, the first is used
  and the tool says so. It also names every cell that is too long, or that the game never shows.
- A new spoken line silences the old voice and shows the words. To have it spoken, put a WAV file in the pack's folder,
  named after the line, and run the tool again: `leon_1_3_a.wav` is Leon's line 1/3 in scenario A, `leon_1_3.wav` is
  for both.
- Changes belong in the sheet: `pack.txt` is made again each time.
- **Notes (files)** has a row for each note. **New title** renames it (at most 47 letters). **New pages** replaces all
  of its pages: put each line on its own line in the cell (Alt+Enter in Excel, Ctrl+Enter in Google Sheets) and a
  line of `---` between pages. A page holds 12 lines and 600 letters, and an empty line leaves a gap. The list has
  only each note's name, so read the old pages in the game, and keep any code or hint a puzzle needs. A workbook made
  before these columns can take them: add **New title** and **New pages** as headings on the notes sheet.

- **Time** beside a spoken line is its `time` (part 3): seconds, or `read`. Empty is as long as the old voice.
- `--check` writes nothing. It says how much of each scenario is written, which lines have words for A and not for B, and
  which nobody has marked as **Checked by ear**, besides what is too long.
- `--split` makes a file for each part of the game (`1_streets_and_station.txt`, `4_sewers.txt`) and not one long
  `pack.txt`, with the notes in `notes.txt`. You can put files of your own beside them, for people or more notes: the
  tool only changes the ones it made.

What the sheet's columns are called is at the top of the tool.

RE-Play's own story comes built into the mod, made the same way. It shows on Your story packs as
`(built in) re_play`: turn it off there to play RE2's words, or write a pack of your own, which wins over it.
A pack written for one hero can say so with `--host pe1` (Parasite Eve's Aya): when RE-Play runs inside another
game, it is left out.

## 7. Share it

Send your pack's folder as a ZIP file. Include only what you made yourself: your text and your recordings. Don't include
the lists of names, or pictures, models or sounds taken from a game. Whoever uses it needs their own discs.

A finished example is in [re_story_example/barry_at_kendos](re_story_example/barry_at_kendos/pack.txt). How the system
works inside is in [RE_STORY_PACKS.md](RE_STORY_PACKS.md).
