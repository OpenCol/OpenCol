# What OpenCol is for

OpenCol keeps *Sid Meier's Colonization* as it was, and lets the community take it further. A
player who wants the 1995 game gets it. A player who wants more turns it on. Nothing new is
forced on anyone who just wants the classic game, and everyone builds on one shared base instead
of each patching the game alone.

This page decides what kind of change a change is. Read it before you open an issue or write
code: the README, [CONTRIBUTING.md](../CONTRIBUTING.md) and [AGENTS.md](../AGENTS.md) all point
here.

## The four kinds of change

| Kind | What it is | Switch | Where it is set |
| --- | --- | --- | --- |
| **Quality of life** | How the game looks, feels and tells you things, and limits the 1994 program set only for its memory. The rules stay the original's. | Yes, most on by default (a raised limit has none) | Settings, `OPENCOL.INI`'s `[Interface]`, `[Input]`, ... |
| **Bug fix** | The original crashes, or contradicts itself. | No: always in the game | (none) |
| **Rule option** | A change to how the game plays that players may disagree about. | Yes, its default decided with the community | `[Rules]`, carried in each saved game |
| **Addition** | New content the original never had: Portugal, bigger maps. | Yes | `[Rules]`, carried in each saved game |

### Quality of life

Larger screens, edge scrolling, the go-to route, the Village Adviser, Combat Analysis in full.
They change what you see and how you play the game, never what the game does: the same turn
gives the same result with them on or off, and the gate proves it.

A limit the 1994 program set only for its memory is quality of life too, raised for everyone
with no switch: 100 trade routes, not 12. No rule needed the 12, and a player who wants fewer
simply makes fewer.

Some show what the original kept hidden (a village's mission, every step of a battle's odds).
That does not change the rules, but it does change what you know, so each one can be turned
off in Settings, and its CHANGELOG line says what it reveals.

### Bug fixes

A bug is fixed for everyone, with no switch, when the original:

- **crashes or corrupts the game**: a ship in a colony when the colony is destroyed; or
- **contradicts itself**: the same thing done two ways gives two results (a trade route
  carries a boycotted good forever, though you can unload it by hand), or the game breaks
  what its own manual or Colonopedia says.

A fix keeps to what the original meant. It does not change what the computer players decide
and gives the player nothing they could not already do. A fix that would is a rule option.

### Rule options

A change to how the game plays that reasonable players may disagree about: whether a Custom
House obeys a boycott, whether colonists may leave a fortified colony, how a computer player
loads its ships. Some players call the original's behaviour a bug, others call it the game.
So it becomes an option, and each player chooses.

- **Value 0 is always the original's rule.** Every option at 0 is the *Classic* game, and the
  gate checks it against the original.
- **Its default is decided for each option, with the community**: in its issue, before it is
  merged. Some are on by default, others off. The default is the 4th field of the option's line
  in `src/port/rules.cpp`; `OPENCOL.INI` gets a line at the default when it has none, and a line
  the player set is never changed. [GUIDE.md](GUIDE.md) lists each option with its default.
- **A game keeps the rules it started with**, through its saved games, whatever `OPENCOL.INI`
  says later.

### Additions

New content: a new nation (Portugal), bigger maps, new units or buildings. An addition is
switched on by its own option, and it is never turned on as a side effect of a fix or another
option.

## Classic and Extended

When the game has a menu for its rules, a new game will offer a choice:

- **Classic**: every rule option at 0 and no additions. The 1995 game's rules, with its bugs
  fixed (above) and the quality-of-life switches as you set them.
- **Extended**: the rule options at their community defaults, and the additions the player
  turns on.
- **Custom**: any option, any value.

Until then the options are lines in `OPENCOL.INI`'s `[Rules]` ([GUIDE.md](GUIDE.md#rule-options)).

## Deciding which kind

```
Does it change what the game does (its state, the computer players, the random numbers,
the saved games)?
  no  -> Quality of life. A switch in Settings.
  yes -> Does the original crash there, or contradict itself?
           yes -> Does the fix change what the computer players decide, or let the player
                  do something they could not before?
                    no  -> Bug fix, for everyone.
                    yes -> Rule option.
           no  -> Is it new content, rather than a different rule for what is there?
                    no  -> Rule option. Its default is discussed in its issue.
                    yes -> Addition, behind its own option.
```

When the answer is not clear, ask in the issue before writing the code: it is a decision for the
community, not for whoever writes the change.

## How a change is decided

1. **An issue** says what changes and which kind it is. For a rule option, it proposes a
   default and why.
2. **Discussion** on the issue (and on Discord): which variant, what the computer players do,
   the default.
3. **The maintainers decide** and write the decision on the issue.
4. **The change** follows [CONTRIBUTING.md](../CONTRIBUTING.md): the gate must pass, and a rule
   option or addition comes with a rules test. Its CHANGELOG line says what it changes and how
   to turn it off ([AGENTS.md](../AGENTS.md)).

## The promise

- **With every option at 0, OpenCol plays by the original's rules**: the gate replays games
  recorded in the 1995 program and compares every turn, screen and saved game. Only bug fixes
  (above) differ, and a recording that reaches one is made again, with the fix noted.
- **The original's saved games load**, and play by the original's rules.
- **Every change can be traced**: an issue, a CHANGELOG line, and, for anything you can see,
  before-and-after pictures.
