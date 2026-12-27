# The balance check

Plays a fixed list of fights **in the real game** with a simple bot, and sets what they cost beside RE2's own
numbers. For a whole playthrough's worth of guesses there are the sims (`../sims/`); this measures.

```
. build/balance.env                                   # where things are, below; yours, not in git
python3 plugin/tools/balance/balance.py play          # all of them, fighting and running, two tries each: ~5 min
python3 plugin/tools/balance/balance.py play first-zombie --tries 4
python3 plugin/tools/balance/balance.py report        # the last run again, against the kept one
python3 plugin/tools/balance/balance.py keep          # the last run becomes the one to compare with (baseline.jsonl)
```

After a change to the balance: `play`, read what got HARDER or EASIER, and `keep` if that is what was wanted.

## Reading it

| Column | What it is |
| --- | --- |
| won, secs | Fights won of those played, and how long a won one took |
| shots, RE2 | Rounds fired for each of the main enemy brought down, and what RE2 needs: its enemy's lives over its gun's middle-distance damage |
| lost | Share of Aya's life the whole fight cost |
| blow, RE2 | Share of her life one blow takes, and what the same blows take of RE2's 200 |
| past, caught, lost | Running to the far end instead: got there, how often a fight started, what it cost |

HARD and EASY are more than half as much again as RE2 (or a death, or half her life gone). CHECK means the try itself
didn't play out: look at its log in `build/balance/logs/` before believing the row.

The bot is no player: it shoots the nearest enemy whenever the gauge is full and backs off from close ones. Trust how a
row moves from one build to the next, and how it stands beside the other rows, before the number itself. A few tries
is a few rolls of the dice: a row that matters deserves `--tries 6`.

## Adding a fight

A line in `fights.tsv`, then `balance.py learn NAME`: Aya walks the room once with fights off and notes the walls she
meets (`walls.tsv`), so that later runs all take the same way.

## What it needs

| Variable | What |
| --- | --- |
| `BALANCE_HARNESS` | The PE kit's `harness` folder (`pedebug`) |
| `BALANCE_GAME` | A game folder of its own with the plugin in it and RE2 scanned; never the one you play |
| `BALANCE_CARD` | A folder with a new game's save: `names`, `block.bin`, `companion.pex` |
| `BALANCE_RUNS` | Where runs may write |
| `BALANCE_SAVES` | RE-Play checkpoints, `<this>/1-00.resave`, and other scenarios' `<this>-claire/...` |
| `BALANCE_DISC1`, `BALANCE_DISC2` | PE's discs |
| `BALANCE_BIO2` | RE2's source (`Bio2/prog`), for its column; without it that is left out |

The game writes where everybody stands to `PE_TEST_RE_PLACES`, a line a tick, and each round fired and landed; it does nothing when that isn't set.
