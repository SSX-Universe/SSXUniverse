# The Mod List

**Workshop**, then **Mod List**. Each installed game has a list of its own.

![The Mod List](images/mod-list.png)

## Adding a mod

- Drop its zip or folder on the window, or
- press **Import mods** and pick one or more.

It goes to the list of its game and is **off** until you switch it on. If a mod with the same id is there already, you're asked whether to replace it.

Older mods made for SSX Mod Manager, with a `ModInfo.json`, are converted as they are added. A level mod with a single course gets [a place of its own on the wheel](Levels.md). The original file stays as it is. Parts that are only for the PCSX2 emulator are left out.

## Texture packs made for PCSX2

A texture pack for the emulator can be added as it is: the `.7z`, a zip, or the unpacked folder. It has to be for the PS2 versions that SSX Universe plays (SLUS-20095, SLUS-20326 or SLUS-20772). Adding a large one takes up to a minute, and it needs as much room again as its pictures.

Switch it on in its game's list, and in **SSX Online**'s for the textures there. Pictures for the emulator's own things, such as films, aren't used.

A pack has the tag **PCSX2 Texture Pack** in the list, which SSX Universe gives it. To make textures of your own, go by [their place in the game](Changing-Game-Files.md) instead.

## Filters

The buttons over the list show only one kind of mod: outfits, boards, music, levels, textures or other, for each kind the game has. **On** and **Off** show only the mods that are switched on or off; press it again to see both. The numbers are still each mod's place in the whole order.

## Order

**A mod further down wins** when two change the same thing.

![Two mods change the sky and the lower one is used](images/order.svg)

New mods are added at the bottom. Textures from an Xbox disc and texture packs for PCSX2 go to the top instead, in that order, so that your other mods show over them. You can move them like any other.

To move one, drag it by the dots, or press **Square** (**M** on a keyboard), move it with up and down, and press Confirm to put it down.

![A mod being moved](images/moving.png)

The list tells you when mods that are on change the same things:

- **Overlaps**: another mod changes some of the same things. That is often fine. Select the mod to see which one it is, in how many things, and which of them wins.
- **Overridden**: other mods win in everything this one changes, so you won't see anything of it. Move it further down, or switch it off.
- **Needs a mod**: it doesn't work without another mod that is off or that you don't have. Select it to see which.

Put a texture pack made for PCSX2 last: it only covers the game's own textures and leaves those of other mods alone.

A mod with courses says how many it **adds**. Those never overlap with anything: each is beside the game's own. Two mods that *replace* the same course do.

## When changes take effect

The next time the game starts.

## SSX Online

Its list shows the outfit, board and texture mods of all your games, with its own switches and order. Mods that change anything else can't be used there. Textures are for your eyes only: other players of a party see their own.

## Removing a mod

**Remove** deletes the mod's zip. A mod that is a folder is opened instead, so your work is never deleted.
