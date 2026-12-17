# DW Afterlife: design

World 1's raising and style, World 3's story, and a full card game.

**[You]** marks a decision made by the project owner. **[Proposed]** marks a detail filled in to make
it work; every number is a starting value for playtesting.

## Pillars

1. Your partner is a creature you look after, not a unit. **[You: style like World 1]**
2. You give orders; Digimon decide how to carry them out. **[You: real-time with orders]**
3. Losing a recruit matters, because it is permanent. **[You]**
4. What you see is what you get: equipment is visible and works the way it looks. **[You]**

## Look and world

- The original scenery, models and animation are the game's look, read from the player's own discs. **[You]**
- Digimon come from Worlds 1 and 2; the map and story are World 3's. **[You]**
- Where a Digimon is in both games, World 1's model is used, because it has more animation. World 2 has no walking,
  so its Digimon get a walk made by the converter. **[Proposed]**
- World 2's Digimon grow into others of the same type at the next stage of life. **[Proposed]**
- Wild Digimon live where World 3 had random battles. Which ones depends on the place, and their level rises along
  the story's route. **[Proposed]**
- World 3 was painted at noon; dusk and night are our own light on top of it. **[Proposed]**
- Until story events and field moves exist, the map adds crossings and station links wherever a place would
  otherwise be sealed. **[Proposed]**
- Training happens at the door of Central Park's training building: choose a drill, then play the timing
  minigame. **[You]** (no World 1 gym)
- Cameras stay where the original artists put them. Characters are lit and cast real shadows. **[Proposed]**

## Party

- One **partner**, plus at most one **recruit** at a time. **[You]**
- Digimon who move into the hub city are residents. They do not use the recruit slot. **[Proposed]**

| | Partner | Recruit |
|---|---|---|
| How you get it | Start of the game | Befriended with gifts [You] |
| Care | Full: hunger, sleep, toilet, mood, discipline | Hunger and mood only [Proposed] |
| Ageing | Yes | Yes, with its own lifespan [You] |
| Death | Reborn as an egg [You] | Gone for good, in battle or of old age [You] |
| Training | Yes | Yes [Proposed] |
| DNA digivolution | Reborn when the fusion's life ends | Lost for good [You] |

### Befriending [Proposed]
Every species has liked and disliked gifts. Gifts fill a friendship meter; attacking empties it. When it is
full, the Digimon offers to join. If the slot is taken, you must say goodbye to your current recruit first.

### Death [Proposed]
- At 0 HP a Digimon is *downed*. A revival item saves it if used before the battle ends.
- A recruit still downed at the end of a battle dies. A partner loses a life and some happiness, as in
  World 1; at no lives, or at the end of its natural lifespan, it is reborn.
- Recruits age too. **[You]** Each one has a different number of days left when it joins, shown before you
  accept.
- As a recruit nears the end it slows down and behaves differently, so its death is never a surprise. One that
  dies of old age leaves a keepsake.
- A recruit's equipment returns to your bag when it dies.

### Rebirth
The partner keeps a share of its stats based on its level. **[You]**

    kept share = 10% + 0.5% x partner level, capped at 50%     [Proposed]

| Level at death | Stats kept |
|---|---|
| 10 | 15% |
| 40 | 30% |
| 80 or more | 50% |

Level resets to 1 at rebirth. Learned techniques stay known, but are usable only by forms able to perform them.
Battles raise **level**; training raises **stats**. This keeps both activities worthwhile.

## Battle

- Real time, on the field, without a separate battle screen. **[You: real-time; rest Proposed]**
- Orders: *attack this, use this technique, defend, keep away, stay close, use item, your call*.
- Discipline sets how quickly and reliably orders are followed. Mood and hunger shift it.
- Orders can go to the partner, the recruit or both.
- A charge gauge fills in battle and powers finishing moves.
- Matchups: Vaccine > Virus > Data > Vaccine, with elements on top.

## Living world

Wild Digimon spawn, live their routines and can grow into threats, but only at your expense.

**Rules [You]**
- They simply spawn. They do not hatch, age or die of old age, and they do not fight each other.
- They gain experience and digivolve **only by defeating your Digimon**.
- The one exception is friendly fire: if an attack meant for your team kills another wild Digimon, the attacker
  gains that experience.
- What they become depends on how they behaved.

**Details [Proposed]**

| How it behaved | Tends to evolve into |
|---|---|
| Hunted your team down | Aggressive, often Virus forms |
| Fought back when provoked, or guarded its ground | Sturdy, often Vaccine forms |
| Mostly roamed and foraged | Agile, often Data forms |

- **Routines:** each has a temperament, gets hungry and tired, and forages, rests, roams or guards a home spot.
- **Careless specials:** a wild Digimon's special attack can catch others beside its target. They never retaliate.
- **After a win** it leaves your team alone for a while, so a defeat does not become a loop.
- **Memory:** its wins against you are shown when you target it, so a returning rival is recognisable.
- **Spawning:** a region refills over time, always out of your sight.
- A wild Digimon's age only starts counting once it joins you as a recruit.

## Equipment

Every item is a visible model, and affects only moves using the body part it sits on. **[You]**
Each technique is tagged with the part that delivers it. **[Proposed]**

| Slot | Example | Effect | Moves affected |
|---|---|---|---|
| Hands | Gauntlets | More attack | Punches |
| Hands | Claw blades | More attack, chance to bleed | Claw attacks |
| Head | Horned helm | More attack and defence | Headbutts, horn charges |
| Jaw | Steel fangs | More attack | Bites |
| Feet | Spiked greaves | More attack | Kicks, stomps |
| Tail | Tail mace | More attack, slower swing | Tail sweeps |
| Body | Chest plate | More defence, less speed | Damage taken |
| Back | Wing guards | Steadier flight | Dives, gusts |
| Face | Focus visor | More accuracy | Beams, breath, projectiles |

- Each species lists the slots its body has: a snake cannot wear gauntlets.
- Weight matters: heavy gear slows small Digimon.
- On digivolving, gear refits if the new form has the slot. Otherwise it returns to the bag.
- Models attach to named skeleton sockets, with per-species scale and offset.

## Training

Each stat has a minigame, and the score decides the gain. **[You]**

| Stat | Minigame [Proposed] |
|---|---|
| HP | Endurance run: keep a steady pace without emptying the stamina bar |
| MP | Meditation: hold a drifting marker inside a shrinking ring |
| Attack | Heavy bag: hit on the beat as targets light up |
| Defence | Boulder block: brace in the right direction at the right moment |
| Speed | Dash course: dodge and jump through obstacles |
| Brains | Memory panels: repeat a growing pattern |

| Result | Stat gain [Proposed] |
|---|---|
| Miss | x0, small mood loss |
| OK | x0.5 |
| Good | x1 |
| Great | x1.5 |
| Perfect | x2, small mood gain |

- Training costs time and adds tiredness. A tired Digimon gets a harder minigame, not a hidden penalty.
- Better gym equipment in the city raises the base gain.
- Accessibility: wider timing, or an automatic "OK" result.

## Digivolution

- Normal: decided by stats, weight, care mistakes and battles, as in World 1. Hints appear in game.
- **DNA**: partner and recruit fuse into one Digimon **until its lifespan ends**. The recruit is gone. **[You]**
  - It cannot be undone. A clear warning names the recruit you will lose and must be confirmed. [Proposed]
  - The result depends on both species. The fusion uses the better of each stat, plus a bonus. [Proposed]
  - It lives for the partner's *remaining* lifespan; fusing adds no time. Fusing early gives a long life
    together, fusing late a short burst of power. [Proposed]
  - The recruit slot stays locked until rebirth: you trade two fighters for one stronger one. [Proposed]
  - The fusion still needs care, trains, gains levels and can lose lives. Running out of lives ends it
    early, like any other death. [Proposed]
  - When it ends, the partner is reborn under the normal rebirth rule. The kept share counts the partner's
    own stats plus anything trained while fused, not the recruit's stats or the fusion bonus. [Proposed]
  - The reborn partner keeps one of the recruit's techniques as a memento. [Proposed]

## Tamer skill tree **[You]**

The tamer levels up separately from Digimon and never loses progress, so a rebirth is never a full reset.
Points come from story chapters, leader battles, first-time discoveries, raising a partner to old age and
card tournaments. All details below are [Proposed].

| Tier | Caretaker | Commander | Explorer | Duelist |
|---|---|---|---|---|
| 1 | See exact hunger and tiredness | Third quick-order slot | Gift preferences shown after one try | Larger card collection binder |
| 2 | Fewer care mistakes from late meals | Orders reach both Digimon at once | Sense rare Digimon nearby | One free redraw of your opening hand |
| 3 | One retry per training session | Charge gauge fills faster | Bigger bag, cheaper travel | Better cards from card shops |
| 4 | Digivolution hints show exact needs | Longer window to save a downed Digimon | Find hidden dungeon rooms | Third deck slot |
| Final | Rebirth cap rises from 50% to 60% | Override: one order always obeyed per battle | Befriend leader-class species | Signature card based on your partner |

- A tier opens after two skills in the tier below, from any branch, so mixed builds work.
- Points can be reset at the hub for a small fee.
- Duelist skills help collecting and consistency, and are switched off in tournaments.

## Card game

A full duel-style card game in the spirit of Yu-Gi-Oh!, with its own rules, card text and layout. **[You]**
All details below are [Proposed].

**Goal:** bring the opponent from 4,000 points to 0. Running out of cards when you must draw also loses.

**Deck:** 40 cards, at most 3 copies of one card, plus a side deck of up to 10 DNA cards.

**Table:** each player has 3 Digimon spaces, 3 support spaces, a deck, a discard pile and a DNA pile.

| Card | Use |
|---|---|
| Digimon | Has a stage, type, attack and defence. Placed in attack or guard position |
| Program | Played on your turn for an immediate or lasting effect |
| Trap | Set face down, triggered on the opponent's turn |
| Gear | Attached to a Digimon with the right body part, as in the main game |
| DNA | Waits in the DNA pile; played by fusing two named Digimon on your table |

**Turn:** draw, main phase, battle, second main phase, end (discard down to 7). The first player skips battle.

**Playing Digimon**
- One free Rookie per turn.
- Champions, Ultimates and Megas are placed on top of a Digimon one stage lower that has survived since your
  last turn. One digivolution per Digimon per turn.
- Digivolving keeps attached Gear and triggers any "when digivolved" effect.

**Battle**
- Each Digimon in attack position attacks once. Vaccine beats Virus, Virus beats Data, Data beats Vaccine:
  the favoured side gains 300 attack.
- Attack against attack: the weaker is discarded and its owner loses the difference. A tie discards both.
- Attack against guard: if attack is higher the guard is discarded with no point loss; otherwise the attacker's
  owner loses the difference.
- With no Digimon in the way, attacks hit the player directly.

**In the world:** duels against residents, rivals and leaders; tournaments at the hub; packs from shops and
rare cards from befriending, discoveries and story moments. No real-money purchases. Story progress never
requires winning a duel. Players can practise against the computer at the hub.

## Interface **[You: technological, because this is a digital world]**

Mockup: `docs/ui-mockup.html`. Details below are [Proposed].

**Idea:** the interface is the tamer's device reading a world made of data. The land is lush nearby and breaks
up into wireframe and loose pixels at its edges. Menus use the same grid.

| Inspiration | What we borrow (the idea, never their art) |
|---|---|
| Digimon Story: Cyber Sleuth | Data-space backdrops and clean digital panels |
| Mega Man Battle Network | Segmented gauges and a grid-based battlefield, used for the card table |
| NieR:Automata | Menus that belong to the character's own system |
| Persona 5 | Slanted battle commands, each tied to one button, with the current choice far larger |

- **Colour:** deep indigo and ice white, with one signal orange that always means "selected or active".
- **Callouts:** information is wired to the thing it describes: a target's panel to the target, a gear slot to
  the body part.
- **Motion:** panels load in steps, like data arriving. Damage and death break a body into pixels. Both are
  replaced by simple fades when reduced motion is on.
- **Battle:** four slanted orders on the face buttons, and a reply showing whether the order was understood.
- **Card duel:** a tilted digital table. Before confirming an attack, the exact result is shown.
- **Skills:** a circuit spreading from the tamer; learned paths light up.
- **World first:** as in World 1, the field stays clear. Needs pop up in bubbles over the Digimon; the clock,
  health and ways out slide in only when they matter or while C is held, with an option to always show or hide
  them. The menu grows out of the tamer, as World 1's does. **[You]**
- **Your tamer:** recolour cap, jacket, backpack, trousers, shoes, hair and skin, and pick a height. **[You]**
- **Types:** colour *and* shape: Vaccine green shield, Data blue square, Virus red spike.
- **No filler:** no meaningless scrolling code or fake readouts. Everything on screen is useful.
- **Readability:** large text, adjustable size, strong contrast, remappable controls.

## World and story

**World 1 look and feel; World 3 story.** **[You]**

- Look: handcrafted, storybook-like areas with fixed or gently guided cameras, now in full 3D with modern
  lighting, day and night. World 1's odd mix of nature and machinery sets the tone.
- Story: the hero enters an online Digimon world, a hack traps its players, and the search for those
  responsible leads across two linked servers.
- The scene-by-scene outline must be checked against the World 3 disc before any writing. The
  dialogue will be rewritten, not copied.

How the two fit together [Proposed]:

| World 3 story element | World 1-style treatment |
|---|---|
| Main city | The hub, half-empty after the hack; residents return as you help them |
| Sectors and their leaders | Themed regions, each with a leader battle that opens the next |
| Second server | A darker mirror of the first world, opened mid-game |
| Trapped players | Quest givers, rival tamers and shopkeepers |
| Partner's lifespan | Must never block the story: a new baby partner can always catch up |

The Digi-Beetle is dropped. **[You]** Randomised dungeons stay as optional areas explored on foot with your
party. **[Proposed]**

## Out of the first version

Guard Teams (the World 3 story already supplies rivals), the Digi-Beetle, online features.

## First playable version

The first milestone is a single field: partner care, real-time orders, one training minigame, visible gauntlets,
one recruit that ages, and wild Digimon that gain experience and digivolve by beating your team.

The full first version is one region, a small hub and one dungeon with: a partner that can be raised, dies and is reborn; one
recruitable species; three minigames; six equipment items; one DNA fusion; one leader battle; the first two
skill tree tiers. The card game is built alongside it as a separate module, starting with 40 distinct cards
and one opponent.

## Content rules

- No original code, text, art, audio or data tables in this repository or any release.
- Decompilation projects are for understanding behaviour and formats. Our code is written new.
- The player supplies the discs. The game verifies them and reads them locally.
- Anything converted or upscaled from a disc stays on that player's machine.
- Requiring a disc lowers legal risk but does not remove it: Digimon names, characters and the World 3
  story still belong to their owners. Keep the project free, and get legal advice before a public release.
