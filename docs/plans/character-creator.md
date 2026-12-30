# Plan: a character creator for SSX Online

- **Status:** begun on the branch `character-creator`, which stays apart from `main` until the owner says otherwise. Characters are put together and
  ride in all three games; there is no screen to make them on yet.
- **Asked for** by the owner on 30 December 2026: "Since most use similar skeletons I think it might be possible to do."

## What the skeletons are

Measured with `character_lab <library> skeletons`:

- Within a game every rider is modelled on **the very same skeleton**, to the millimetre, and made larger or smaller as a whole when they ride
  (`Anatomy::size`, 0.7 for Kaori to 2.0 for the Far East Myth).
- SSX (2000)'s and SSX Tricky's are the same one: shoulders 36.4 cm apart, upper arm 30.6, forearm 24.6, thigh 38.6, calf 45.7. SSX (2000)'s neck and
  ankles differ by a centimetre or two from rider to rider.
- SSX 3's differs by a few centimetres: 31.9, 26.2, 25.5, 37.3 and 45.9, and its hips are narrower (17.9 for 23.5).

So a piece of any rider fits any other of these games almost as it is.

## How it works

- A made character is a **recipe** (`online::Recipe`, `made_character.h`): whose body they start from, whose head, top, hands, legs and feet they have,
  each with an outfit, and how they are built (height, heft, shoulders, head, arms and legs, within limits). As text:
  `base=tricky/rider/brodi;head=ssx3/rider/allegra;legs=tricky/rider/eddie;height=108`.
- They are content of a game of their own, `made` (`MakeMadeContent`): the id is `made/rider/<which>` and the recipe takes the place of the outfit. So
  what keeps, sends and records outfits already has room for one, and nothing of a game ever leaves the player's machine: each puts the character
  together from its own installs (rule 8). A piece of a game that isn't installed is the base's.
- `MakeCharacter` gives a figure on one bone for each `BodyPart`, without moves. Every game's `Style::AdaptCharacter` takes it in as it does another
  game's rider, so no game knows of made characters.
- **Cutting.** What hangs together under one picture and is only about one region stays whole: a jacket keeps its collar and hem. One mesh that covers several
  is cut between them. Both sides keep a little past the cut, tucked under the other, and a cut top reaches down to low trousers.

## What is left

1. A screen: pick each piece from a list, sliders for the build, the character turning beside it. That needs `Content::Stand` for made ones, which can stand
   as the base's own game has its riders (adapted by that game's style, handed out by `Standing::Finer`).
2. Saving several, with names, and choosing them in the lobby. Names for others to see in the race, and who has no picture gets a drawn one.
3. Parties, the waiting room and ghosts: the text already fits, but none of this was tried. Outfits from mods inside a recipe need `OutfitSharing` to look into it.
   Five SSX 3 outfits could be longer than `kLongestOutfit`.
4. Voices: they are silent now, as each game knows its own riders by id. The base's could be used.
5. Colours of each piece; hair, hats, glasses and backpacks apart from the head and top. SSX 3 has those as pieces already.

## Known limits

- Guests' faces don't move, and hair and what dangles goes along stiffly, as with any rider in another game.
- Some of SSX 3's trousers have the hem of a shirt modelled on them (Moby's).
- Whether the build changes how somebody rides hasn't been measured. It has to be before their runs may count on a leaderboard.

## Working on it

Configure with `-DSSX_CHARACTER_LAB=ON`, then `character_lab <library> picture out.png "<recipe>" ...` draws them without a GPU or a window, and `parts` lists what a
figure consists of. To ride one: `--online-course=ssx3/course/ARA1 --online-game=tricky --online-rider=made/rider/1 "--online-outfit=<recipe>"`.
