# FreeCol and the original game: where their rules differ

FreeCol's *Classic* rule set sets out to play like the 1994 game. FreeCol never had the
original's code, though: its rules were worked out from play reports and the manual, and in many
places they differ. This page lists every difference found by reading both codes side by side:
the original's (DOS 3.0, as OpenCol reconstructs it in `src/game/`) and FreeCol's.

Use it when an issue or a rule option says "FreeCol does it this way": it tells you what
FreeCol really does, where, and whether its Classic rules already copy the original.

**What was compared.** FreeCol at git `b210fe106` (1.2.x), its Classic rule set
(`data/rules/classic/specification.xml`), and its own default rule set, the *FreeCol rules*
(`data/rules/freecol/specification.xml`, which extends Classic). Read in October 2026. Nothing was
run: every line is from reading code, and the few FreeCol findings read but not traced are
marked *(read, not run)*. FreeCol's own documentation (its manual, the 2014 wiki page "What Would
Col1 Do?") was read too; where it disagrees with FreeCol's code, the code is taken.

**Citations.**

| Prefix | File |
|---|---|
| `src/game/...` | the original's code in this repository |
| `NAMES.TXT:n` | the game's own `NAMES.TXT` (DOS 3.0), line n |
| `FC/...` | FreeCol's `src/net/sf/freecol/...` |
| `CS:n` | FreeCol's `data/rules/classic/specification.xml`, line n |
| `FS:n` | FreeCol's `data/rules/freecol/specification.xml`, line n |
| `MAN:n` | FreeCol's manual, `doc/FreeCol.tex`, line n |

Difficulty levels are written in the original's order, Discoverer to Viceroy; FreeCol calls
them veryEasy to veryHard. *d* is the difficulty, 0 to 4.

## Contents

1. [FreeCol's two rule sets](#1-freecols-two-rule-sets)
2. [Combat: odds and modifiers](#2-combat-odds-and-modifiers)
3. [Combat: results on land](#3-combat-results-on-land)
4. [Naval combat](#4-naval-combat)
5. [Units](#5-units)
6. [The War of Independence and the REF](#6-the-war-of-independence-and-the-ref)
7. [The King, taxes and boycotts](#7-the-king-taxes-and-boycotts)
8. [The market](#8-the-market)
9. [Immigration and Europe](#9-immigration-and-europe)
10. [Colonies and production](#10-colonies-and-production)
11. [Squares and terrain](#11-squares-and-terrain)
12. [Land and who owns it](#12-land-and-who-owns-it)
13. [The natives](#13-the-natives)
14. [Lost City Rumours](#14-lost-city-rumours)
15. [Exploration, the map and movement](#15-exploration-the-map-and-movement)
16. [Diplomacy between Europeans](#16-diplomacy-between-europeans)
17. [Founding Fathers](#17-founding-fathers)
18. [Score and the end of the game](#18-score-and-the-end-of-the-game)
19. [What only FreeCol has](#19-what-only-freecol-has)
20. [1994 bugs the original keeps](#20-1994-bugs-the-original-keeps)
21. [What matches](#21-what-matches)
22. [Open points](#22-open-points)

## 1. FreeCol's two rule sets

These options are set differently in the two rule sets (`CS:4630-4770`, `FS:120-174`). The
Classic value is the original's unless the row says otherwise.

| Option | Classic | FreeCol rules |
|---|---|---|
| A colony with a stockade keeps 3 colonists (`minimumColonySize`) | on | off (`FS:31-42`); OpenCol's rule option `colonists-may-leave-stockades` |
| Amphibious attacks (`amphibiousMoves`) | off | on, at −75% |
| The REF appears beside its target (`teleportREF`) | on | off: it sails in, can be sunk at sea, and sails one turn faster (`FS:79-84`) |
| The Custom House ignores boycotts (`customIgnoreBoycott`) | on | off; with de Witt it may sell boycotted goods |
| The player picks a teacher's student (`allowStudentSelection`) | off | on |
| Missions improve trade, sight and teaching (`enhancedMissionaries`) | off | on |
| Points for exploring every region (`explorationPoints`) | off | on |
| A unit with no cargo may trade with a village (`emptyTraders`) | off | on |
| A new colony claims every square around it (`claimAllTiles`) | on | off |
| Bells stop at 100% rebels (`bellAccumulationCapped`) | on | off |
| Hammers, bells and crosses over the need carry over (`saveProductionOverflow`) | on (**the original loses them**) | off |
| Every unit gets off a ship that enters a colony (`disembarkInColony`) | on (`CS:4739`) | off (`FS:156`) |
| Colonies may be founded during the war (`foundColonyDuringRebellion`) | off | on |
| Ships under repair are captured with their colony (`captureUnitsUnderRepair`) | off | on |
| Crosses added to the need per immigrant (`crossesIncrement`) | 2 at every level | 2/3/4/6/10 by difficulty (`FS:90-113`) |

The FreeCol rules also breed horses from grain only, so fish no longer feeds them (`FS:25-56`),
give Coronado a lasting view of every foreign colony (`FS:61-67`), and let Pocahontas lift mission
bans (`FS:72-75`).

## 2. Combat: odds and modifiers

- **The random numbers.** The original reseeds `rand` from the BIOS clock in 24 places, which
  gives streaks of wins and losses ([issue #1](https://github.com/OpenCol/OpenCol/issues/1)). FreeCol uses
  one seeded generator. The odds are the same, A/(A+D): one roll of 1..A+D in the original
  (`src/game/combat/combat.cpp:1088`), a real number in [0,1) in FreeCol
  (`FC/common/model/SimpleCombatModel.java:110, 627`).
- **"Great" results.** FreeCol calls the lowest 10% of the win band a great win and the highest
  10% of the loss band a great loss (`SimpleCombatModel.java:628, 640`); they decide promotion
  and sinking. The original has no such idea: promotion and sinking have formulas of their own
  (sections 3 and 4).
- **How bonuses add up.** The original adds terrain or settlement and fortify bonuses in
  quarters and applies them once, `str*(4+bonus)/4` (`src/game/combat/defense.cpp:115-119`).
  FreeCol applies each percentage in turn, so they multiply. A fortified defender: in a colony
  without walls ×2.0 against ×2.25, in hills ×2.5 against ×3.0, in forest ×2.0 against ×2.25.
- **Colony walls.** The original's colony bonus is one figure: none +50%, stockade +100%, fort
  +150%, fortress +200%, and fortifying adds +50% only without walls or with a stockade
  (`defense.cpp:87-91, 115`). FreeCol keeps the colony's +50% (`CS:2973-2976`) and the walls'
  +100/150/200% (`CS:2602, 2617, 2631`) as two modifiers, which multiply: stockade ×3, fort ×3.75,
  fortress ×4.5; with a stockade a fortified defender gets ×4.5 where the original gives ×2.5
  (`SimpleCombatModel.java:61, 573-582`). *(read, not run)*
- **Ambush.** In the original the defender's terrain bonus goes to the attacker on any terrain,
  marsh and swamp included, in two cases: natives attacking a European in the open who is not
  fortified, and during the war the human attacking any European in the open, fortified or not,
  unless the attacker stands in a colony (`defense.cpp:93-113`). FreeCol ambushes only on forest,
  hills and mountains (`CS:504-763`), never a fortified defender, and natives ambush the REF too
  (`FC/common/model/Unit.java:2051-2058`).
- **Artillery attacking in the open (−75%).** The original applies it when the target square has
  no settlement and the defender is not fortified (`combat.cpp:975-979`); FreeCol when the
  attacker is not fortified or in a settlement, whatever the defender (`SimpleCombatModel.java:405-414`).
- **Unarmed defenders.** The original halves a defender whose defence is below 2 when the
  attacker's attack is above 1 (`combat.cpp:993-996`): colonists, pioneers, scouts, wagons,
  unarmed braves. FreeCol has nothing like it.
- **Difficulty in combat.** The original gives the human +(4−d) points on attack and defence
  (`combat.cpp:971-972, 994-995`); on Discoverer and Explorer halves the computer's attacks on the
  human, protects young colonies and doubles the human's attack on Discoverer
  (`combat.cpp:1050-1077`); gives natives no attack on a nation's last colony (`:1071`); gives a
  human colony that holds half the nation's people +4×(4−d) defence (`:1075`); and gives the
  Crown +5%×d on open land (`:1040`). FreeCol has none of these.
- **Bombard +50% against colonies.** The original gives it to the Crown, and after the
  intervention to every European, the rebels too (`combat.cpp:1021-1026`); FreeCol to the REF only
  (`CS:3009`).
- **Spain's +50%.** The original: only when attacking a village square (`combat.cpp:981-983`).
  FreeCol: against any native unit, braves in the open too (`CS:3040`).
- **Cargo on a ship.** The original takes 1 point on its ×8 scale for every full slot, goods or
  units (`defense.cpp:48-51`): about 6% a slot on a caravel, 0.5% on a Man-of-War. FreeCol takes
  12.5% for every hold of goods (`CS:49`; `SimpleCombatModel.java:496-511`).
- **Attacking with part of a move.** The penalty is the same (moves/3). The original also asks
  the human first and never lets the computer attack with less than a full move
  (`combat.cpp:871-886`); FreeCol has no such check.
- **Braves against artillery.** In the original unarmed braves attacking a human's artillery
  always lose, and then raid anyway (`combat.cpp:1089-1094`). FreeCol has no such rule.

## 3. Combat: results on land

- **Promotion.** The original promotes soldiers and dragoons who are not experts with a chance
  close to the loser's share of the strength, so an upset promotes more often; ± d for the human
  and the computer, −10 for a criminal, −5 for a servant (`combat.cpp:681-728`). FreeCol promotes
  only on a great win (`SimpleCombatModel.java:870-881`), and an unarmed colonist who wins a defence
  can be promoted too.
- **A losing attacker.** In the original an out-of-bounds map read makes every European attacker
  that loses on land count as offshore, so it is destroyed, not demoted
  (`combat.cpp:182-183`; [issue #2](https://github.com/OpenCol/OpenCol/issues/2)). FreeCol always
  demotes.
- **What is captured.** The original captures colonists, wagon trains and treasure, and kills
  pioneers, missionaries and scouts (`combat.cpp:174-176, 202-230`). FreeCol also captures
  missionaries (a Jesuit becomes a free colonist, `CS:1368-1378`).
- **Revere.** In the original a colony with no soldier and 50 muskets is defended by a random
  colonist as a strength-2 unit; no muskets are used, and if it loses the colony falls
  (`combat.cpp:903-907, 1237-1238`). In FreeCol the colonist takes up 50 muskets, loses them if
  beaten, the colony is not taken on that loss, and the next colonist re-arms while muskets last
  (`SimpleCombatModel.java:736-774, 823-834`).
- **The defender of a colony without soldiers.** The original picks a random colonist
  (`combat.cpp:896`); FreeCol the best defender (`FC/common/model/Colony.java:2791-2806`).
- **Taking a colony.** The original takes `gold×pop/popsum` from the loser, nothing during the
  war, and the colony loses a third of its bells (`combat.cpp:1380, 1444-1455`). FreeCol takes a
  random amount up to `gold×(units+1)/(pop+1)`, during the war too, and leaves the bells
  (`Colony.java:2846-2853`).
- **Natives attacking a colony.** In the original a brave that *loses* next to a colony still
  raids it: a roll against the walls, then goods stolen, a building burned, a ship damaged or gold
  taken. A fort stops burning, a stockade stops theft of gold, a fortress stops damage to ships
  (`combat.cpp:474-502, 1511-1512`). In FreeCol natives pillage only after a win against an
  unarmed defender, and only in a colony with no stockade (`FC/server/model/ServerPlayer.java:3687-3760`;
  `Colony.java:1824-1830`); a brave that loses just dies.
- **Natives taking horses and muskets.** The original: only in the open; braves that beat
  dragoons or scouts take the horses, braves that beat soldiers take the muskets
  (`combat.cpp:1262-1273`). FreeCol: anywhere, colonies too; a scout dies without giving up its
  horses (`SimpleCombatModel.java:836-838`), and the goods are added to the brave's home village
  (`ServerPlayer.java:2963-3009`).
- **A beaten armed or mounted brave.** The original gives the tribe its muskets or 25 horses
  back half the time (`combat.cpp:183-191`). In FreeCol they are lost.
- **Converts after an attack on a village.** The original: if the attacker has a mission there,
  a convert at chance 4 in 13, +4 for a Jesuit mission, +4 for Spain, +4 with Sepúlveda, −4 with
  Las Casas (`combat.cpp:1574-1609`); missions are not burned. FreeCol: a convert at about a tenth
  of 50..10% by difficulty, Spain +200%, Sepúlveda +20%; otherwise, on most wins, every mission of
  the attacker's in that tribe burns (`SimpleCombatModel.java:631-632, 795-815`;
  `Unit.java:3729-3746`). *(read, not run)*
- **Destroying a village.** In the original a village shrinks by one with each defeat and is
  destroyed at size 1; the attacker stays where it is (`combat.cpp:1209-1218`). In FreeCol it is
  destroyed when its last unit dies, and the attacker moves in (`ServerPlayer.java:2493-2505`).
- **Treasure from a village.** The original: a camp 1 in 7 (Spain 1 in 4) for 200-400, a
  village 1 in 3 for 300-800, a capital ×2, Cortés a sure treasure and ×1.5, Aztecs
  (2-6)×1000 (capital 4-10, Cortés +6, Spain +3), Inca (2-6)×1600 (capital 2500, Cortés +1000, Spain
  +500) (`combat.cpp:1614-1680`). FreeCol: a camp 20% for 200-300, a village 50% for 300-800, Aztecs
  5000-9000, Inca 4200-12600, more with a capital or Cortés, nothing for Spain (`CS:3102-3330`).

## 4. Naval combat

- **Evasion.** The original lets only a defending ship weaker than its attacker evade, at chance
  speed/(sum of speeds), drawn after the battle, so it can cancel a win (`combat.cpp:1143-1162`;
  [issue #3](https://github.com/OpenCol/OpenCol/issues/3)). In FreeCol every ship can evade: evasion takes 20%
  of the attacker's loss band (`SimpleCombatModel.java:618-636`).
- **Sunk or damaged.** The original sinks a ship beaten by a ship with guns when a roll of
  1..guns+hull is above its hull (`combat.cpp:296-303`), then applies rules by fleet size: before
  the war an armed loser sinks if its owner has more of that type than colonies, or more than 8
  armed ships; an unarmed loser sinks if its owner has more than 8, or it is a caravel after turn
  80; a Crown Man-of-War is never sunk while the Crown has fewer than 2 (`combat.cpp:304-334`). A
  winner without guns only damages. FreeCol sinks on a great win, or when there is nowhere to
  repair (`SimpleCombatModel.java:722-733`).
- **Repairs.** The original's time depends on the winner: a frigate beaten by a caravel is
  repaired in 1 turn, by a frigate in about 6 (`combat.cpp:374-389`). FreeCol always takes about 5
  turns (`Unit.java:2114-2120`).
- **The whole square.** The original's naval battle hits every ship on the defender's square,
  each rolling for its cargo and its sinking, and the winner moves in (`combat.cpp:1251-1253,
  434-447, 1488-1497`). FreeCol fights the one defender, and the winner stays.
- **Taking cargo.** In the original any winning ship takes the loser's cargo, an unarmed one that
  wins a defence too (`combat.cpp:270-291`). In FreeCol only privateers, frigates and Men-of-War.
- **Forts firing at ships.** The original's fort fires even with no artillery, strength
  `walls×(artillery+1)×4`, as a full battle that can damage or sink every ship on the square
  (`src/game/colony/colony.cpp:158-226`). FreeCol's fort fires only with artillery
  (`SimpleCombatModel.java:166-176`; `ServerPlayer.java:1946-1965`).

## 5. Units

| Unit | Original | FreeCol |
|---|---|---|
| Continental Army | 4/4 (`NAMES.TXT:310`) | 5/5 (colonist +3, then the soldier role; `CS:2057-2070`) |
| Continental Cavalry | 5/5 (`NAMES.TXT:313`) | 6/6 |
| King's Regulars | 5/5 (`NAMES.TXT:307`) | 6/6 (`CS:2072-2086`) |
| King's Cavalry | 6/6 (`NAMES.TXT:309`) | 7/7 |
| Armed braves | 2/2 (`NAMES.TXT:321`) | 3/2 (`CS:1184-1187`) |
| Mounted warriors | 3/3 (`NAMES.TXT:323`) | 4/3 (`CS:1208-1211`) |
| Scout | 1/1 (`NAMES.TXT:306`) | 1/2 (`CS:981`) |
| Man-of-War moves | 5 (`NAMES.TXT:319`) | 6 (`CS:2134`) |
| Man-of-War sight | 1 (`src/game/map/exploration.cpp:95-97`) | 2 (`CS:2135`) |
| Man-of-War tools | 900 (`NAMES.TXT:319`) | 300 (`CS:2140`); neither game lets you build one |

- **Veterans.** The original's +50% is for the soldier and dragoon units only
  (`defense.cpp:39-43`); FreeCol's belongs to the veteran unit type, so an unarmed veteran defends
  at 1.5 (`CS:1960-1963`).
- **Hardy pioneers.** The original halves the work time rounding down (`src/game/units/orders.cpp:130,
  223`); FreeCol rounds up (`Unit.java:1330`).
- **Damaged artillery** is a flag in the original (−2 strength, `defense.cpp:35`), a unit type in
  FreeCol; the numbers agree.

## 6. The War of Independence and the REF

- **The other Europeans.** The original removes them from the game at the declaration, their
  units deleted (`src/game/politics/independence.cpp:66-79, 1042-1044`). In FreeCol they stay.
- **Units off the map.** The original seizes every unit in Europe or at sea either way
  (`independence.cpp:1045`). FreeCol spares ships sailing to the New World
  (`FC/server/control/InGameController.java:1401-1424`).
- **The Continental Army.** The original, on the rebels' first war turn: in colonies above 50%,
  `pop×(SoL−50)/50` veteran soldiers or dragoons on the colony square, at least 1, at most half
  the colony (`independence.cpp:1120-1165`). FreeCol, at the declaration:
  `(units+2)×(SoL−50)/100` veterans of any job, unarmed workers too (`InGameController.java:1446-1485`).
  After that the original promotes veterans to Continentals for the human only (`combat.cpp:685-715`).
- **The natives.** The original's tribes may join the Crown during the war (section 13). FreeCol,
  at the declaration, makes the least hostile tribe hate the REF and the most hostile declare war
  on the rebels (`InGameController.java:1482-1555`).
- **Founding Fathers.** The original stops electing them after the declaration; bells count
  only toward the intervention (`src/game/politics/congress.cpp:405, 414-415`). FreeCol goes on
  electing them (`FC/common/model/Player.java:1356-1358`).
- **The intervention force.** Both send it at 2000+1500×d bells. The original sizes it by
  formula from the intervening nation's people, strength, army and frigates, and lands it one
  Man-of-War and up to 6 units a turn, straight into a coastal colony; the player keeps the
  Man-of-War (`independence.cpp:642-795, 1021-1041`). FreeCol sends a fixed force for the
  difficulty, one more of each land type every 50 turns, all at once (`CS:3501-3522`;
  `FC/common/model/Monarch.java:575-588`).
- **Mercenaries in the war.** The original offers some on a third of the war turns that bring no
  intervention: 2 to 2+(4−d)/2 units with a cavalry or an artillery, as veteran Continentals,
  landed in a colony (`independence.cpp:1188-1225`). FreeCol makes one offer at the declaration
  (`InGameController.java:1557-1566`; `Monarch.java:780-814`).
- **Mercenaries before the war.** The original: a 1 in 21 chance a turn that a European at peace
  offers 1-4 veteran dragoons, or soldiers and artillery (`independence.cpp:1228-1284`). FreeCol has
  Hessian and monarch mercenaries, but as written their price is multiplied by `mercPrice/100` in
  integers, which is 0, so the offers are dropped and never made (`Monarch.java:759`;
  `InGameController.java:781-797`). *(read, not run)*
- **How the REF grows.** In the original the Crown's gold buys REF units, and that gold is the
  tax on every sale in Europe and by Custom House, treasure fees, boycott back-taxes and the cut
  of galleon treasure, plus (8d+10) a turn that doubles in 1600, 1700 and 1750
  (`independence.cpp:1083-1110`; `src/game/europe/europe.cpp:1191-1192`; `colony.cpp:339-348`). So a
  nation that trades more and pays more tax faces a bigger REF. In FreeCol adding to the REF is
  one of the King's random actions, unrelated to trade (`Monarch.java:440-456, 618-650`).
- **Landing.** The original lands one Man-of-War with up to 6 units a turn beside the colony
  with the most Tories and the fewest defenders; units in the way are deleted, and the ships go
  back for more (`independence.cpp:356-639`). FreeCol Classic brings the whole REF at once, to
  entry squares its AI picks (`InGameController.java:493-528`); the FreeCol rules make it sail.
- **Tory uprisings.** The original raises soldiers beside the most Tory, least defended colony
  when the Crown has no forces left in the New World (`independence.cpp:248-344`). FreeCol has none.
- **Winning.** The original: the Crown holds no colony, has fewer than 8 land units in the New
  World (fewer than 1 if it never took a colony), and fewer than 4 left in Europe
  (`src/game/turn/turn.cpp:154-180`). FreeCol: the REF holds no colony and is out-matched, and its
  artillery passes to the rebels (`ServerPlayer.java:573-615`; `InGameController.java:567-586`).
- **Losing.** The original: no coastal colony, no colony, or the Crown holding 90% of all the
  people, with warnings at 3 ports, 3 colonies and 80% (`turn.cpp:182-228`). FreeCol: no coastal
  colony (`ServerPlayer.java:452-457`).
- **Declaring.** The original needs 50% rebel sentiment (`independence.cpp:1335`); FreeCol also a
  coastal colony and a year no later than 1800 (`CS:67-85`).
- **The War of the Spanish Succession.** The original: when the human reaches 50%, or declares,
  the weakest computer nation gives everything to the second weakest (`independence.cpp:99-186`).
  FreeCol: after 1600, when anyone passes 50%, the weakest computer nation below 50% gives
  everything to the strongest (`CS:86-98`; `FC/server/model/ServerGame.java:344-490`).
- **Independence for the computer.** The original grants a computer nation independence
  peacefully when its support is high enough (`turn.cpp:233-275`). FreeCol never does.

## 7. The King, taxes and boycotts

- **When the tax rises.** The original: on a fixed schedule from turn 30, every 18, 15, 12 or 9
  turns (to 1600, 1700, 1750, after), 4 turns later on Discoverer and 4 earlier on Viceroy
  (`europe.cpp:3155-3167`). FreeCol: a weighted random action of the King's each turn after a
  grace period (`Monarch.java:424-461`).
- **By how much.** The original rolls `1..1000 + 5×(2×sentiment − tax) + population + gold/100 +
  turn/30`: below 100 the tax falls 2-5, then +1, +2, +3-4 or +5-8 (`europe.cpp:3169-3209`), so big,
  rich, rebellious nations get bigger raises. FreeCol raises by `1 + rand(3 + turn/adj)` and cuts
  only while the tax is above 30, never below 20 (`Monarch.java:110, 381-392, 480-503`).
- **The highest tax.** 75 at every level in the original (`europe.cpp:2039`); 50/60/65/70/75 by
  difficulty in FreeCol (`CS:3469`).
- **The tea party.** The original picks the goods at random, weighted by the nation's trade, in a
  coastal colony, the one holding most of them (`europe.cpp:2047-2093`), and adds the destroyed
  amount to that colony's bells (`europe.cpp:2122-2134`). FreeCol picks the most valuable goods in
  any colony, inland too, gives the colony +50% bells for 25 turns, and makes the computer players
  answer too (`Player.java:1854-1866`; `ServerPlayer.java:4024-4078`).
- **Lifting a boycott.** The original: the ask price ×500 at every level, and a computer nation's
  boycotts are lifted free (`europe.cpp:1432-1462`). FreeCol: the price at the time of the party
  ×300 to ×700 by difficulty (`ServerPlayer.java:4070-4073`).
- **Losing a ship bought in Europe lowers the tax** in the original (`combat.cpp:407-420`). FreeCol
  has no such rule.
- **Treasure.** The original: in your own galleon the Crown takes the tax, at most 50%
  (`src/game/europe/voyages.cpp:323-338`); the King's transport costs `max(2×tax, 50+5d)%`, at most
  90, with no tax after (`combat.cpp:740-778`). FreeCol: the transport costs 50-70% by
  difficulty, and then the full tax is taken on what is left, on your own ship too
  (`Unit.java:3797-3806`; `InGameController.java:1080-1082`).
- **The King's wars.** The original: for the human only, never with Franklin, and always with
  gold and veteran soldiers in Europe (`europe.cpp:3075-3150`). FreeCol: a random action, with
  support only sometimes, when the player is the weaker side (`InGameController.java:713-746`); the
  King can also make peace, send land units when you are at war and short of gold, or cut taxes
  (`Monarch.java:446-447`).
- **The King's frigate.** The original offers one every 8 turns while colonies are blockaded or
  more than 3 besieged and you have no frigate, for +10% tax (`turn.cpp:105-127`). FreeCol gives one
  free frigate, once, after privateers attack you (`Monarch.java:401-403, 600-606`).

## 8. The market

- **How prices move.** The original keeps a pressure figure per good and nation: each sale adds
  to it, each purchase subtracts, and the price moves one step when it passes a threshold, at
  most one step a turn, the rest carried over (`europe.cpp:111-149, 965-1000`). FreeCol prices
  from the amount in the market, `initialPrice × initialAmount / amountInMarket`, worked out again
  every 100 goods (`FC/common/model/MarketData.java:319-385`).
- **Recovery.** The original moves each good by a fixed amount every turn (`NAMES.TXT:255-287`):
  raw goods and the four manufactured goods recover, while trade goods, tools and muskets get
  cheaper; the Dutch market drifts twice as fast on odd turns. FreeCol moves only goods that have
  been traded, by random amounts (`ServerPlayer.java:1767-1800`).
- **Linked prices.** The original prices rum, cigars, cloth and coats against each other's sales,
  so equal sales settle near 12, and pulls sugar, tobacco, cotton and furs the same way
  (`europe.cpp:65-106`). In FreeCol each good is priced alone.
- **Starting prices.** Random in the original, one roll per good shared by all nations
  (`europe.cpp:3343-3354`). Fixed in FreeCol (`CS:103-179`).

  | Good | Original bid/ask | FreeCol sell/buy |
  |---|---|---|
  | Food | 0-2 / 8-10 | 1 / 9 |
  | Sugar | 3-6 / 5-8 | 2 / 4 |
  | Tobacco | 2-4 / 4-6 | 2 / 4 |
  | Cotton | 1-4 / 3-6 | 2 / 4 |
  | Furs | 3-5 / 5-7 | 2 / 4 |
  | Lumber | 1 / 6 | 1 / 6 |
  | Ore | 2-5 / 5-8 | 4 / 7 |
  | Silver | 19 / 20 | 16 / 18 |
  | Horses | 1-2 / 2-3 | 1 / 3 |
  | Rum, cigars, cloth, coats | about 11 / 12 | 10 / 12 |
  | Trade goods | 1-2 / 2-3 | 1 / 3 |
  | Tools | 1 / 2 | 1 / 3 |
  | Muskets | 2 / 3 | 1 / 3 |

- **The gap between bid and ask** is 1 in the original for silver, horses, the manufactured
  goods, trade goods, tools and muskets (`NAMES.TXT:279-287`); 2 in FreeCol.
- **Limits.** The original has a floor and a ceiling per good: manufactured goods can sell for up
  to 19, and lumber never changes price (`NAMES.TXT:272-287`). FreeCol has one rule, buy at most 19
  and sell at least 1, and caps raw goods and the goods made from them at their starting price +2,
  so rum, cigars, cloth and coats stop at 12 (`MarketData.java:41-44, 328-336`).
- **Difficulty** changes how far a human's sale moves prices in the original
  (`europe.cpp:956-963`); not in FreeCol.
- **Other nations' trade.** In the original every sale or purchase moves all four markets in
  full; the Dutch market feels others' sales at two thirds (`europe.cpp:970-991`). In FreeCol the
  other markets move by a random 5-30%, and the Dutch get −50% on their own trades
  (`ServerPlayer.java:1734-1750`; `CS:3013-3018`).
- **Help for the computer.** The original caps the computer's price for muskets, tools and horses
  by difficulty, and its trades move prices 32% less (`europe.cpp:150-163`). FreeCol multiplies
  the computer's sale income instead (`ServerPlayer.java:1290-1312`).
- **After the declaration.** The original freezes every price (`europe.cpp:3224-3225`). FreeCol
  starts a fresh market at the starting prices, which ends every boycott
  (`InGameController.java:1427`).

## 9. Immigration and Europe

- **Crosses needed.** The original: `2×(colonists and units of the nation) + 8`, at most 4000,
  worked out again every turn, so it grows with every birth and purchase; ×(8−d)/8 for the
  computer, ×2/3 for England (`europe.cpp:3026-3056`). FreeCol: 15 to begin with, then +2 for every
  immigrant (`CS:4705`; `Player.java:1269-1283`).
- **Crosses over the need** are lost in the original (`europe.cpp:3246`); kept in FreeCol Classic
  (`Player.java:1221-1232`).
- **Colonists waiting on the docks.** The original adds 2 crosses a turn; after the first
  immigrant, −2 for every colonist waiting instead (`europe.cpp:3031-3047`). FreeCol adds 2 and
  takes 4 for every colonist waiting (`FC/common/model/Europe.java:336-345`), harsher from two on.
- **Who comes.** The original: criminals, servants and free colonists at chances that grow with
  the human's difficulty, else an expert not already on the docks (`europe.cpp:2324-2387`).
  FreeCol: the same weights at every level, free colonist, servant and criminal 20 each, each
  expert 1 (`CS:1814-1990`).
- **The first docks.** The original: a servant, or a criminal on Viceroy; experts on Discoverer
  and Explorer; Spain always a missionary (`europe.cpp:3316-3329`). FreeCol's lists differ, with no
  Spanish missionary (`CS:3413-3434`).
- **The recruit price.** The original: `(recruits + d + 7)×20`, 140 to 220, less the crosses
  already collected, never below `max(price/5, 100)` (`europe.cpp:2402-2407`). FreeCol: 200, +20 or
  +30 a recruit, never below 80 (`Europe.java:58-61, 307-314`).
- **A veteran soldier** sometimes arrives as a dragoon in the original (`europe.cpp:236-240`); never
  in FreeCol.
- **Who gets the easy levels' help.** The original gives the starting gold, the experts on the
  docks and the veteran soldier to the human only (`europe.cpp:3288`;
  `src/game/start/game.cpp:1430`); FreeCol to every player.

## 10. Colonies and production

- **Rebel sentiment.** The original keeps a store that decays: each turn the cap loses 1/64 and
  gains 2 a colonist, the bells lose 1/64, so holding 100% takes about 2 bells per colonist every
  turn (`colony.cpp:383-395`; `src/game/colony/colony_rules.cpp:121-134`). FreeCol keeps a stock that
  each colonist draws 1 bell from (`Colony.java:1251-1305`).
- **Bells toward Founding Fathers.** The original counts every bell made (`colony.cpp:310-311`);
  FreeCol the bells left after the colonists' share (`Colony.java:1253, 2507`).
- **The production bonus.** The original updates it once a turn and drops +2 only below 95%
  (`colony.cpp:401-416`); FreeCol switches it at exactly 50% and 100% (`Colony.java:1337-1351`).
- **The Tory penalty.** The original: `−⌊Tories/(10−d)⌋`, with no limit, for the human only
  (`colony_rules.cpp:1195-1201`). FreeCol: at most −2, for every player, and a colony at 50%
  rebels has none (`Colony.java:1314-1351`).
- **Bolívar** gives the human +20%; the computer gets `(pop+3)/5` bells per colony instead
  (`colony_rules.cpp:130-132, 1489-1491`). FreeCol gives everyone +20% (`CS:2909`).
- **Starvation.** The original warns first and kills a colonist only on a later short turn; on
  Discoverer and Explorer nobody starves before 1520, then only by chance; the computer ignores
  shortfalls under 3 (`colony.cpp:539-578`). FreeCol kills a colonist the turn food runs out
  (`FC/server/model/ServerColony.java:766-790`).
- **Help for the computer's colonies.** The original gives them +d/2 food (`colony.cpp:318-321`),
  sells or stores what the warehouse cannot hold (`colony.cpp:653-671`), and adds the tools a
  finished build lacks (`colony.cpp:629-630`). FreeCol has none of these.
- **The warehouse.** The original loses the excess but keeps an excess of 1
  (`colony.cpp:678-679`); FreeCol loses all of it (`ServerColony.java:589-595`).
- **Hammers over the cost** are lost in the original when a build finishes (`colony.cpp:113`);
  carried over in FreeCol Classic (`FC/common/model/BuildQueue.java:162-180`).
- **Buying the build.** The original: 13 a hammer, tools at the Europe price +4, doubled if no
  hammer is in yet (`src/game/colony/colony_screen.cpp:3096-3103`). FreeCol: 20 a hammer, tools at
  110%, never doubled (`Colony.java:1136-1154`).
- **Schools.** The original: the teacher's 4, 6 or 8 turns for every step, criminal to servant
  too; the pupil is drawn at random from the colony's criminals, servants and free colonists when
  the time is up; progress runs with no pupil and is lost if there is none; rebel sentiment
  changes nothing (`colony.cpp:450-485`). FreeCol: 4 turns for criminals and servants, a fixed
  student, least skilled first, progress only while there is one, and the production bonus or the
  Tory penalty changes the time (`CS:1467-1475`; `Unit.java:1462-1486`).
- **Becoming an expert by working.** The original: sugar, tobacco and cotton planters and fur
  trappers only, at 1 in 100 (servant 1 in 200, criminal 1 in 300, straight to expert), and only
  while the nation has no expert of that kind (`colony.cpp:510-531`). FreeCol: free colonists only,
  by experience, at up to 4% a turn, in all 9 square jobs (`FC/server/model/ServerUnit.java:993-1018`).
- **Distillers.** The original lets 4 work in the distillery (`colony_screen.cpp:152`); FreeCol 3.
- **A colony without a stockade** defends at +50% in the original; at 0 in FreeCol (section 2).
- **Siege.** In the original nobody may leave a colony except as a soldier or dragoon while the
  enemy next to it is stronger (`colony_screen.cpp:19-101`), and the human's Custom House stops
  while the colony is besieged or blockaded (`colony.cpp:325-326`). FreeCol has neither.
- **Buildings.** The original's data has Town Hall levels 2 and 3 and a Capitol that can never be
  built (`NAMES.TXT:177-198`; `colony_rules.cpp:2262`). FreeCol gives every colony a chapel, a depot
  and a "country" building the original does not have (`CS:2561, 2634, 2659`).
- **The Custom House.** The original sells every ticked good once it reaches 100, keeping 50; a
  new colony has every raw and manufactured good ticked; no tax during the war
  (`colony.cpp:333-346, 820-829`). FreeCol sells everything above a level the player sets (50 by
  default), ticks nothing by default, and keeps taxing during the war
  (`ServerColony.java:839-860`; `FC/common/model/ExportData.java:36-57`).
- **Trade routes.** The original: 12 routes of 4 stops; at each stop it unloads the listed goods
  in full with no warehouse check, skips boycotted goods even at a colony, loads the most valuable
  listed good first, 100 at a time, never tops up a part-full hold and empties the colony;
  entering one's own colony ends the move (`src/game/units/orders.cpp:455-514`; issues
  [#4](https://github.com/OpenCol/OpenCol/issues/4), [#5](https://github.com/OpenCol/OpenCol/issues/5),
  [#6](https://github.com/OpenCol/OpenCol/issues/6), [#9](https://github.com/OpenCol/OpenCol/issues/9)).
  FreeCol: no limits; it unloads everything not on the load list, checks the warehouse, loads in
  list order topping holds up, leaves the export level behind, skips stops with nothing to do, and
  offers Europe as a stop from the start (`FC/common/model/TradeRouteStop.java:207-226`).
- **Limits.** The original allows 48 colonies and 32 colonists in a colony (`colony.cpp:789-793`);
  FreeCol has no fixed limit.

## 11. Squares and terrain

- **Fish in the ocean.** The original: 1 with 8 water neighbours, 2 with 6-7, 4 with 3 or more
  land neighbours; a river bonus only on the river's own square (`colony_rules.cpp:1163-1177,
  1255`). FreeCol: 2, or 4 with 3 or more land neighbours, +1 on any ocean square next to a river
  mouth (`FC/server/generator/TerrainGenerator.java:716-729`).
- **The expert fisherman** makes +2 in the original (`colony_rules.cpp:1193, 1209-1213`), +3 in
  FreeCol (`CS:1830-1834`).
- **Major rivers.** The original adds the extra step only when no other bonus applied, and never
  to food (`colony_rules.cpp:1255-1259`). FreeCol always doubles the river's bonus (`CS:1253-1275`).
- **The expert lumberjack** gets +2 from a road or river in the original (`colony_rules.cpp:1246`),
  +4 in FreeCol, which doubles it.
- **Hudson** doubles furs after the road and river bonus in the original (`colony_rules.cpp:1264-1265`),
  before them in FreeCol (`CS:2835-2840`).
- **Silver on a mountain with no resource.** The original: 0, or exactly 1 with a road or an
  expert (`colony_rules.cpp:1236-1241`). FreeCol: 1, doubled for an expert, +1 for a road, up to 4
  (`CS:754-759`).
- **Resources.** The original puts one fixed resource per terrain on a set pattern, 2 squares in
  every 16 (`src/game/map/map.cpp:262-276`); mixed forest always gets beaver. FreeCol places 10% at
  random (`CS:4915`); mixed forest gets furs or timber.
- **Mines running out.** The original keeps one counter per colony, fed by worked silver and
  minerals, and at 50 removes those resources; ore never runs out, and a spent silver deposit
  still gives the mountain's own silver (`colony.cpp:130-157, 726-735`). FreeCol gives each
  resource its own amount, ore included (`CS:206-224`).
- **The colony square on easy levels.** The original gives +2 food and +1 of the second good on
  Discoverer and +1 food on Explorer, on every terrain (`colony_rules.cpp:1413-1416, 1450-1451`);
  FreeCol changes only desert, scrub and arctic.
- **Clearing forest.** The original sends 20 lumber (40 for a hardy pioneer), or with a lumber
  mill (terrain lumber+1)×20, to one's own colony within 3 squares, and never uncovers a resource
  (`orders.cpp:129-153`). FreeCol sends 20 (10 from scrub), ×3 with a mill, to the colony that owns
  the square, and uncovers a resource 5% of the time (`CS:1278-1350`).
- **A finished road** gives the nearest colony 10 hammers in the original (`orders.cpp:229-231`);
  nothing in FreeCol.

## 12. Land and who owns it

- **European land.** The original has no lasting ownership: a square is closed to a colony only
  while another colony works it (`colony_rules.cpp:1578-1590`). FreeCol owns squares for good:
  Classic claims every square around a new colony, and an owned square stays closed to others even
  when nobody works it (`Player.java:3251-3256, 3437-3443`).
- **Units blocking a square.** In the original only a fortified foreign European soldier, or a
  human's pioneer, blocks a colony's square; natives never do (`colony_rules.cpp:1555-1570`). In
  FreeCol any armed foreign unit does, braves and nations at peace included (`Player.java:3393-3404`).
- **Native land.** The original works it out when it is needed, never stores it: any square
  within 1 of a camp or village, 2 of an Aztec city, 3 of an Inca city, of the nearest village on
  the same land, with nothing extra for a capital, and none before contact
  (`src/game/natives/anger.cpp:27-47`; `colony_rules.cpp:1610-1652`). FreeCol stores it per square,
  gives capitals one more ring, and has natives own land before contact (`CS:3103-3312`).
- **The price.** The original: a formula of the difficulty, the tribe's level, how much land the
  tribe has already sold, the distance and the nation's size, ×2 on a resource, × the tribe's
  anger, ×1.5 at a capital; the computer pays a simpler price (`src/game/natives/villages.cpp:300-328`).
  FreeCol: 40-80 by difficulty × the square's production, + 100 (`Player.java:3245-3268`).
- **Taking land.** The original asks the human only while at peace with the tribe, and takes the
  land without asking at war; taking angers the tribe by d+5, more nearby and on a resource
  (`colony_screen.cpp:1630-1666`; `colony_rules.cpp:370-397`). FreeCol always offers pay or steal,
  and stealing adds 200 tension (`ServerPlayer.java:2153-2177`).
- **Pioneers on native land.** The original never asks: a road angers the tribe by d+3, clearing
  by d+5, and plowing open land is free (`orders.cpp:166-260`). FreeCol needs the square claimed
  first (`FC/client/control/InGameController.java:2962-2967`).
- **The colony square** on native land is always free in the original (`colony.cpp:782-860`). In
  FreeCol it depends on the difficulty: always, the first colony, the first colony and tribes not
  met, or never (`CS:3451`; `Player.java:3465-3497`).

## 13. The natives

- **How anger is kept.** The original: each tribe has an anger of 0-100 toward each European,
  each village a grudge of its own (128 is hostile), and small changes collect until 8 of them make
  one point (`villages.cpp:42-97`; `src/game/natives/natives.cpp:979-996`). FreeCol: a tension of
  0-1100, passed between villages and their tribe (`FC/common/model/Tension.java:30-96`;
  `FC/server/model/ServerIndianSettlement.java:325-338`).
- **What angers them each turn.** The original: every colony within 6 squares by its people,
  buildings and distance; armed units within 2; other nations' missions in the village; less for
  France and with Pocahontas (`villages.cpp:141-298`). FreeCol: armed units, colony squares and owned
  squares nearby, less for a missionary (`ServerPlayer.java:1859-1915`).
- **Calming down.** The original rolls per village, so a tribe with more villages calms faster,
  and calms nobody after the declaration (`natives.cpp:941-953`). FreeCol takes a fixed amount off
  each turn (`ServerPlayer.java:1917-1922`).
- **When they attack.** The original has no state of war with natives: braves raid by a score per
  square, and even a calm tribe raids easy prey 1 time in 8 (`natives.cpp:357-450, 748-772`).
  FreeCol has war, cease-fire and peace, changed by tension (`FC/common/model/Stance.java:66-88`).
- **Demands.** The original: always goods, made when a brave visits a colony or a wagon train;
  a refusal raises the village's grudge but brings no attack (`src/game/ai/diplomacy.cpp:446-582`).
  FreeCol: gold if the colony has no goods, and an attack at once if refused while tension is high
  (`FC/server/ai/mission/IndianDemandMission.java:157-211, 403-413`).
- **Gifts and begging.** The original's gifts come with visits, and a hungry tribe begs for half
  the food of a colony with 75 or more (`diplomacy.cpp:212-425`). FreeCol: a gift at 5% a turn, no
  begging (`FC/server/ai/NativeAIPlayer.java:462-554`).
- **Learning a skill.** The original takes the skill from the village's own land and level, so a
  village can teach a distiller or a tobacconist; it never kills the colonist
  (`natives.cpp:2030-2143`). FreeCol takes it from a list per tribe, and a hateful village kills the
  learner (`InGameController.java:2617-2668`).
- **Speaking to the chief.** The original kills the scout at anger 75, or by a chance that grows
  with anger; the Arawaks are riskier; otherwise promotion, tales and gold are a third each
  (`natives.cpp:2169-2258`). FreeCol kills only in a hateful village, promotes 1 time in 10, tells
  tales 4 in 10, and gives gold by village type (`InGameController.java:3495-3584`).
- **Missions.** The original: a mission always succeeds at peace; converts come when a brave
  visits a colony, at chance (level+2)/16; a convert left alone outside a colony dies after 8
  turns (`natives.cpp:1128-1203`; `diplomacy.cpp:362-379`; `turn.cpp:32-46`). FreeCol: an angry
  village kills the missionary; converts come from a counter and walk into a colony within 10;
  they never die (`ServerIndianSettlement.java:151-186`).
- **Denouncing a mission.** Different weighted chances (`natives.cpp:1205-1297`;
  `InGameController.java:1783-1833`).
- **Inciting a tribe.** The original prices it by the tribe's strength and anger, less for
  France and one's own missions, at least 500 (`natives.cpp:2348-2475`). FreeCol: 5000-10000 by
  tension, at least 650 (`InGameController.java:2463-2521`).
- **Demanding tribute.** The original: a contest of strength, paid in goods sent to the nearest
  colony, once per village (`natives.cpp:2261-2346`). FreeCol: gold, once every 5 turns, always
  +200 tension (`InGameController.java:1711-1771`).
- **Trade.** The original: prices from the supply and demand of the village's land; only its top
  3 goods for sale; the goods it last traded refused; a ship buys a quarter load; an angry village
  may destroy a wagon train or ship (`natives.cpp:1299-1529, 1591-1621, 1867, 2007-2028`). FreeCol:
  prices from stock and wanted goods; one buy, one sell and one gift a visit; ships pay 20-40% less;
  nothing destroyed (`FC/common/model/IndianSettlement.java:832-1024`).
- **Growth.** The original: a village fields one brave and trains a new one only when it is lost;
  no famine (`natives.cpp:908-937`). FreeCol: 4-12 braves a village, births from food, famine
  (`ServerIndianSettlement.java:509-604`).
- **Horses and muskets.** The original keeps them for the whole tribe, and tribes that meet take
  the larger herd count (`natives.cpp:1055-1060`; `diplomacy.cpp:1971-1978`). FreeCol keeps them per
  village, 25 to a brave (`CS:1145-1200`).
- **First contact.** The original: anger starts at 0-14, +2d toward a human; meeting caps it at
  20; shunning sets it to 100 for good, with no missions or tribute (`src/game/natives/settle.cpp:116-118`;
  `diplomacy.cpp:114-160`). FreeCol: tension 100, peace always; refusing adds 300 and bans missions;
  the first landing square is free (`ServerPlayer.java:4263-4277`).
- **During the war.** The original: each tribe at anger 25 or more may join the Crown each turn,
  burn the rebels' missions and be re-armed (`natives.cpp:1015-1037`). FreeCol: see section 6.
- **Missions burned.** The original burns them at full anger (`villages.cpp:69-74`); FreeCol only
  after attacks (`Unit.java:3744-3747`).
- **Placing villages.** The original: one per free 5×5 area, about one per 25 land squares at
  every level, each joining the nearest tribe (`settle.cpp:140-296`). FreeCol: a minimum distance by
  difficulty, more villages on harder levels (`CS:3453`).
- **Village sizes.** The original's villages hold 3/5/7/9 (capitals 4/7/10/13); FreeCol's camps
  4-6, villages 6-8, cities 8-12. Whether the two measure the same thing is not clear.

## 14. Lost City Rumours

- **The odds.** The original: nine outcomes at about 1 in 9 each (Fountain of Youth, Cibola,
  ruins, burial mounds, vanished, nothing, a tribe's gift, holy shrines, survivors), each with
  conditions; difficulty does not change them (`src/game/map/lost_city.cpp:73-168`). FreeCol: good
  and bad shares set by difficulty, 11/75 to 37/17 (`FC/common/model/LostCityRumour.java:179-271`).
- **Scouts.** In the original a scout is one level better and a seasoned scout two; each level
  adds to the roll and makes vanishing and shrines rarer (`lost_city.cpp:63-88`). In FreeCol only a
  seasoned scout gets +10%, and it never vanishes.
- **de Soto** in the original helps scouts only, re-rolling bad results; in FreeCol every rumour
  is good, for every unit (`LostCityRumour.java:196-217`).
- **Amounts.** Ruins 30-240 in the original, a gift 8-80, Cibola 2100-7000, the Fountain 8
  immigrants (`lost_city.cpp:97-243`). FreeCol's ranges depend on difficulty; the Fountain brings
  6-10 (`ServerUnit.java:438-645`). FreeCol also has an outcome the original lacks: a colonist
  becomes a seasoned scout.
- **Burial grounds.** The original asks before digging, then angers the nearest tribe by a chance
  (`lost_city.cpp:196-237`). FreeCol has them only on native land: the tribe becomes hateful and
  goes to war (`ServerUnit.java:416-429`).

## 15. Exploration, the map and movement

- **Sight.** The original: 1, 2 for the galleon, privateer and frigate, 2 for land units with de
  Soto, +1 for a scout; beyond the next square land units see only their own land and ships only
  water (`exploration.cpp:49-103`). FreeCol: sight per unit type, everything in range.
- **Coronado.** The original shows 11×11 around every colony when he joins, and around every
  colony founded later (`exploration.cpp:26-47`; `colony.cpp:859-861`). FreeCol shows them once.
- **The Pacific** brings a woodcut in the original; exploration points with the FreeCol rules.
- **The map.** The original's is 58×72 squares (`src/game/map/generate.cpp:257-750`); FreeCol's 40×100
  diamonds, about 57×71 squares, with options for land, temperature and humidity (`CS:4835-4933`).
- **Rumours on the map:** one on half of the 4×4 blocks in the original, about 1 square in 32
  (`map.cpp:252-313`); 1 per 35 land squares at random in FreeCol (`CS:4897`).
- **High seas.** The original has a sea lane on the east side, and in the west a ship sails to
  Europe off the map's edge (`generate.cpp:606-646`; `src/game/units/move_rules.cpp:165-235`).
  FreeCol has high seas along both edges (`FC/common/model/Map.java:2305-2360`).
- **Start positions.** The original places the four nations on set rows of the sea lane, the human
  on one of the middle two (`generate.cpp:731-750`); FreeCol picks east-coast squares at random.
- **A move that costs more than the moves left.** The original: a unit with all its moves always
  goes; otherwise it goes at chance moves-left/cost, and a failure spends the moves
  (`src/game/units/move.cpp:178-184`). FreeCol has a fixed rule: it goes if the cost is at most the
  moves left + 2 (`Unit.java:2227-2251`).
- **Entering a colony** ends a ship's or wagon's move in the original (`move.cpp:240-252`); not in
  FreeCol (`MAN:1316-1320`).
- **The crossing to Europe.** The original passes through transit stages, with a 10% chance of an
  extra turn for a nation with 3 ships or more, which Magellan removes (`voyages.cpp:16-46`).
  FreeCol takes 3 turns, 2 with Magellan (`CS:4634, 2809-2812`).
- **Warships slowing ships.** The original rolls for every armed ship next to the square, and forts
  add to it (`diplomacy.cpp:1824-1930`). FreeCol makes one roll against the strongest ship, and forts
  do nothing (`ServerUnit.java:363-409`).

## 16. Diplomacy between Europeans

- **Relations.** The original has only "met" and "at peace"; met without peace is war
  (`src/include/game/treaty.h`). FreeCol has war, cease-fire, peace and alliance (`Stance.java:100-130`).
- **Talks with the human.** The original sends scripted envoys at each meeting and every 16 turns:
  claims, tribute, demands for goods, threats, offers of peace, paid peace; at peace the human can
  ask the envoy to withdraw, for gifts, or to fight a third nation or tribe; after a treaty the
  computer waits `(4−d)×2+4` turns before it may attack, half that with Franklin
  (`diplomacy.cpp:828-1822`). FreeCol has open negotiation: gold, goods, colonies, units and
  relations, through a scout or at first contact (`InGameController.java:1845-1905`).

## 17. Founding Fathers

All 25 are in both, with the same types and ages. The weights agree except Minuit (9,1,0 in
the original, `NAMES.TXT:439`; 9,1,1 in FreeCol, `CS:2785`) and Hudson (10,1,0, `NAMES.TXT:445`;
10,1,1, `CS:2835`): a weight of 0 means the original never offers them after 1700.

- **The bells a father costs.** The original: a different base for the human (48 to 112 by
  difficulty) and the computer, ×1.5 in 1600, 1650, 1700 and 1750 (`congress.cpp:382-398`).
  FreeCol: one cost for everybody, no growth by year.
- **Cortés.** The original's King's transport costs only the tax rate, village treasure is sure
  and larger, and natives fear the nation more when it demands tribute (`combat.cpp:761-766`;
  `natives.cpp:2285`). FreeCol: the transport is free, and treasure follows its own ranges.
- **de Witt.** In FreeCol (its own rules) he also lets the Custom House sell boycotted goods while
  at peace with a European nation (`Player.java:1803-1809`).
- **Revere.** See section 3. The original never uses up muskets; FreeCol takes 50 on a loss.
- **John Paul Jones.** The original's frigate is already sailing to America; FreeCol's waits in
  Europe.
- **Magellan.** The original removes the chance of an extra turn at sea; FreeCol takes one turn
  off the crossing.
- **Coronado and de Soto.** See sections 14 and 15. In the original a chief also never kills a
  scout of a nation with Coronado (`natives.cpp:2156-2160`).
- **Bolívar.** See section 10.
- **Penn.** The original's +50% applies to preachers only (`colony_rules.cpp:1341`); FreeCol's to
  the building's crosses.
- **Sepúlveda and Las Casas.** The original also changes how much missions calm or anger a tribe
  and the chance of converts after an attack (`natives.cpp:963-967, 1151-1153`). FreeCol gives
  Sepúlveda +20% converts, and Las Casas only his one-time upgrade of converts.
- **La Salle.** FreeCol also gives a stockade to colonies captured later
  (`ServerPlayer.java:4476-4494`).
- **Franklin.** The original also halves what the computer asks in talks; FreeCol makes peace
  50% likelier.
- **Pocahontas.** The original halves only rises in anger; with the FreeCol rules she also lifts
  mission bans.

## 18. Score and the end of the game

- **The score.** The original counts colonists only (free colonist 2, servant, criminal or
  convert 1, expert 4), Founding Fathers 5 each, gold/1000, −(d+1) for every village burned,
  rebel sentiment, bells/100 after the intervention, a bonus for an early revolution only if it
  is won, and a multiplier for independence and difficulty (`src/game/screens/score.cpp:41-360`).
  FreeCol counts every unit, ships too (Man-of-War 8), the colonies' bells, regions discovered,
  −50 for destroying a whole tribe, and the early bonus at the declaration, won or lost
  (`ServerPlayer.java:155-171, 858-888`; `InGameController.java:1396-1397`).
- **Losing early.** The original ends the game if a nation has no colony by 1600
  (`turn.cpp:333-341`). In FreeCol units alone keep it alive (`ServerPlayer.java:470-560`).
- **The end.** The original warns in 1790 and 1840, and ends the game in 1800 if independence has
  not been declared, else in 1850 (`turn.cpp:278-354`). FreeCol never ends the game itself: its last
  year is read by nothing, and 1800 only stops a declaration (`CS:81, 4799-4802`).
- **Winning.** In the original only by winning independence (`turn.cpp:134-178`). FreeCol Classic
  also lets the last European standing win (`CS:4777-4781`).

## 19. What only FreeCol has

- Up to 8 European nations: Portugal, Sweden, Denmark and Russia, with naval, building, farming
  and fur-trapping advantages, and advantages chosen or turned off (`MAN:145-148, 2395-2450`).
- Multiplayer, an isometric map, rules and mods written in XML.
- Natural disasters and building upkeep (off by default), grain as a good of its own, lakes and
  great rivers as squares of their own.
- Region naming, a build queue, export levels, a map editor, custom difficulty, and play after
  defeat as a "revenger".

## 20. 1994 bugs the original keeps

OpenCol plays these as the original did unless a rule option changes them; FreeCol never had
them.

- A European attacker that loses on land is destroyed, not demoted (`combat.cpp:182-183`).
- Holy shrines fire only when the nearest village is one of the first three in its table
  (`lost_city.cpp:128-131`).
- A missionary counts as a Jesuit when denouncing only if its specialty is cotton planter
  (`natives.cpp:1258`).
- Refusing a tribe's plea for food angers the wrong nation (`diplomacy.cpp:325`).
- When a capital is destroyed, the clearing of grudges hits the wrong tribe or none
  (`combat.cpp:1693-1694`).
- The score counts a non-colonist unit with the previous unit's specialty (`score.cpp:140-155`).
- Losing a ship bought in Europe lowers the tax by the next unit's value, and never for artillery
  (`combat.cpp:407-420`).
- The longer voyage from the Pacific is worked out and never used (`voyages.cpp:31-45`).

## 21. What matches

Checked in both codes and the same:

- **Combat:** the odds A/(A+D); the attack bonus +50%; terrain defence; no terrain bonus inside a
  settlement; fortify +50% and where it stops; the movement penalty; defending artillery in the
  open −75%; artillery in a colony against natives +100%; village defence (camps and villages
  +50%, capitals +100%, Aztec and Inca +100%, their capitals +200%); popular support in attacks on
  colonies; the demotion chains; captured veterans become free colonists; natives never capture
  units; a beaten ship goes to the nearest drydock, else Europe; a burned capital makes the tribe
  give up.
- **Units:** moves, strength and holds of the colonists, soldiers, dragoons, pioneers,
  missionaries, artillery, wagon trains, treasure and every ship but the Man-of-War; build costs;
  Europe prices (artillery 500, +100 each); every training price.
- **Independence:** the first REF (15+8d regulars, 5+5d cavalry, 2+6d artillery, 2+3d
  Men-of-War); the intervention threshold; units in Europe seized; treasure tax-free during the
  war; 1800 and 1850.
- **Europe:** starting gold 1000/300/0/0/0; tax on sales, none on purchases; 100 at a time; boycotts
  block trading and arming; Fugger lifts them; the tea party's choice; Brewster; England's cheaper
  crosses; training prices fixed.
- **Colonies:** +1 at 50% and +2 at 100%; 2 food a colonist and 200 to grow; horse breeding;
  warehouses 100/200/300; hammers kept when the build changes; building costs; 3 workers a
  building and 3/6/9 production; Jefferson, Paine, the printing press and newspaper; teachers per
  school level; docks for fishing; 8 squares around a colony; Minuit's free land; wagon trains.
- **Map and movement:** 1492, one turn a year, two seasons from 1600; starting units; roads and
  rivers 1/3; no ships up rivers; landing uses the whole move; no amphibious attacks (Classic);
  pioneer work times; first contact on meeting; 7 Cibola treasures at most.

## 22. Open points

Read in FreeCol's code but not traced or run; worth a FreeCol test before anyone relies on them:

- the walls' bonuses multiplying with the colony's (section 2);
- missions burning on most attacks on a village (section 3);
- the mercenary offers costing 0 and never being made (section 6).

Not settled from either code: how the original's village sizes compare with FreeCol's; whether
FreeCol gives river movement on diagonals. FreeCol's own pages say where it thinks it differs, and
many of those notes date from 2014 and have since been fixed; the code above is the current state:
its manual ("Differences between the rule sets", `MAN:139`) and the wiki page
[What Would Col1 Do?](https://sourceforge.net/p/freecol/wiki/What%20Would%20Col1%20Do%3F/).
