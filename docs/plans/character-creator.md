# Plan: a character creator for SSX Online

- **Status:** begun on the branch `character-creator`, which stays apart from `main` until the owner says otherwise. They are made in the Workshop,
  under Characters, saved, picked in SSX Online's lobbies (Character, Custom) and ride in all three games.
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
  each with an outfit, and how wide they and how large their head is, within limits. As text:
  `base=tricky/rider/brodi;head=ssx3/rider/allegra;legs=tricky/rider/eddie;heft=108`.
- They are content of a game of their own, `made` (`MakeMadeContent`): the id is `made/rider/<which>` and the recipe takes the place of the outfit. So
  what keeps, sends and records outfits already has room for one, and nothing of a game ever leaves the player's machine: each puts the character
  together from its own installs (rule 8). A piece of a game that isn't installed is the base's. Where the body's own game is missing, a stand-in has whatever
  there is of the pieces: the body is then of whoever gives the first piece that is here, or of somebody of any game that is.
- `MakeCharacter` gives a figure on one bone for each `BodyPart`, without moves. Every game's `Style::AdaptCharacter` takes it in as it does another
  game's rider, so no game knows of made characters.
- **Cutting.** What hangs together under one picture, without a step in its texture, is a garment, and goes to one region as a whole: a jacket keeps its
  collar and hem, a glove its cuff. Only what is one garment over several regions (one-piece suits, bare hands and feet) is cut between them. Where pieces of two
  riders meet, they are pulled to each other (`Meeting`): a sleeve or trouser leg reaches down to the glove or shoe, and that comes the rest; trousers come up to the
  hem of the top and get as wide as it is, or go under it. What is still open is filled with what the sleeve or trousers ended in at home. What is worn under
  something is kept inside it (`Cover`), and trousers well up under a top aren't drawn. Overalls are of the top as far as the bib, and who has no hands, feet or
  head of their own to give (Churchill) leaves those that were there.
- **Sewing.** `Seams` keeps the edges where each piece was cut, or ends by itself, and sews those that don't reach each other together at the neck, the waist, the
  wrists and the ankles. The edges of each side become one outline around the joint (`OutlineOf`), with however many corners. Between two outlines `Fill` builds
  rows that leave the one the way its surface was going and come into the other the same way, and `Zip` joins the last row to the other outline by the shortest
  edges, whatever the numbers of corners. It goes with the bones of both, so a seam stays closed as the rider moves, and its texture is that of the inner piece,
  turned back at the edge. Where one piece is under the other the shape goes in as a lining, folded back between them, for when they bend. One bare neck on
  another's bare shoulders gets a picture of its own, which goes from the one skin to the other. `Openings` closes what is left open where the rest of a rider
  was, such as a long coat without its trousers, in the plain colour of its cloth. Legs without hips (Snowballs') leave the top's own shorts.
- **What only one rider needs** is a `PieceNote` from their own game (`Character::notes`): nothing is sewn to bare bones (Gutless) or a machine (Churchill's
  legs), JP's wide trousers are drawn in at the waist, and Bunny San is parted along his belt, the cow above her tail. Try a rule for everybody first: long hair goes with the head, and
  what is sewn to a suit, such as the cow's udder, with the half that it hangs on.
- **Looking for gaps.** `character_lab <library> inside [<every nth pair>] [<nth of> <parts>]` measures how much of the inner sides of clothes can be seen, standing
  and crouched, and `picture ... crouch inside` paints them. Some of that is meant: wide cuffs, ribs, fur over a shoe. `character_lab <library> gaps [<every nth pair>]` says between which riders pieces are apart, and how far; its ankles
  include thin legs in wide shoes, which only look open to it. `character_lab <library> islands <rider>` lists the garments.

## Where they are made

- `launcher::CharacterCreatorScreen` shows a `launcher::CreatorSource`, which `app::CharacterMaker` is: it loads each change on a thread and draws them. A rider
  chosen for a piece comes in what the player dressed them in for SSX Online; the Outfit button beside a piece opens that rider's outfit screen for this
  character alone. A piece can be the body's own rider in another outfit.
- That screen only lists what can be seen of the piece (`Wardrobe::ShowOnly`). SSX 3's clothes are sorted into styles, those of one cut, each with its textures.
  Reset to the default outfit takes everything of theirs back to what they wear at first.
- Paint beside a piece opens the Outfit Studio with what they have on there (`Wardrobe::Painting`): that piece of clothing in SSX 3, the whole outfit in the other
  two games. What is finalized is a mod like any other, switched on, and put on the character (`Wardrobe::WearMod`).
- `Content::Stand` of made ones (`MadeStanding`) has them stand as the base does in their game's menus. The light is that game's, so whoever
  draws them by it repaints them to its `PaintWhite` first.
- `app::MadeCharacters` keeps them in `online/characters` of the saves folder: `characters.txt` has a line for each (id, picture, recipe, name). An id is never given
  to another one. Their recipe is what `outfitOf` says they wear, which is all that goes to a party or into a ghost.
- **Painted pieces are shared** in a party like any painted outfit (ADR 0010, `OutfitSharing`), if both players share: all of them go as one, with 42 numbers for the
  pictures of each rider the pieces are from. It is named after the first of those riders, a name that the official server takes as it is. Whoever lacks one of
  the games sees the painted pieces of the others.
- Their runs stay on this machine (`bestRuns`): the server knows none of them.
- In every game they ride exactly as whose body they have (`Character::as`), to the last bit: the skeleton, the size and how high they stand
  (`Anatomy::stance`) are that rider's, whatever else they have on, and there is no choosing of them (the owner's decision). Boots of others are made to end
  where that rider's do. A recipe from before, with a height or longer legs, is read without those.
- They have the voice of whose body they have (`VoiceOf`), and in lists and results the name that the player gave them. Nobody else is told of that name:
  others see "Custom character" where it isn't the player's own name that is shown.

## What was tried

On one computer: making, changing, saving and deleting them, by the keyboard; both launcher looks, 4:3 and 21:9, Vulkan and Direct3D 12; a race under each game's
rules; a party of two, each with one of their own and seen by the other; the waiting room; and ghosts, which come out the same to the last bit.

## What is left

1. The live server refuses the runs of others in a party with one of them, as it doesn't know that rider. Its next version takes them.
2. Five SSX 3 outfits could be longer than `kLongestOutfit`, which the creator says.
3. Colours of each piece; hair, hats, glasses and backpacks apart from the head and top. SSX 3 has those as pieces already.

## Known limits

- Guests' faces don't move, and hair and what dangles goes along stiffly, as with any rider in another game.
- Some of SSX 3's trousers have the hem of a shirt modelled on them (Moby's).
- Their runs aren't sent to the server's leaderboards, though they ride as their base does (the owner's decision, for now), nor is a run that anybody else had with
  one of them in the race. The lobbies say so (`EventLobbyScreen::NotKept`).

## Working on it

Configure with `-DSSX_CHARACTER_LAB=ON`, then `character_lab <library> picture out.png "<recipe>" ...` draws them without a GPU or a window, and `parts` lists what a
figure consists of. `character_lab <library> fair <game> <course> [<nth> <of so many parts>]`
rides a minute as every rider, on their boards and in outfits by chance, and as somebody made of them, and says who came out otherwise: run it after a change
to how they are put together. To ride one: `--online-course=ssx3/course/ARA1 --online-game=tricky --online-rider=made/rider/1 "--online-outfit=<recipe>"`.
