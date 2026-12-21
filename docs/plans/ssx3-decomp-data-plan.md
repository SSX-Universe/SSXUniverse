# Plan for the SSX 3 decomp: make the C++ build complete without the retail executable

For whoever manages [SSX3Decomp](https://github.com/GlitcherOG/SSX3Decomp). It can be read on its own. The list that
goes with it is [ssx3-decomp-missing-data.csv](ssx3-decomp-missing-data.csv). What SSX Universe does afterwards is in
[ssx3-source-only-build.md](ssx3-source-only-build.md).

- **Status:** proposed. Nothing has been changed in the decomp.
- **Checked against:** `ab757bbbe` (2026-12-20), by reading the source. The decomp was not built for this.

## The problem

SSX Universe compiles the decomp's C++ (what `-DSKIP_ASM` leaves) as a native program. That build has almost all of the
code, but not all of the data: many variables are declared `extern` and never defined in C++. In the matching build
their bytes come from `SLUS_207.72`, through splat. In the C++ build `INCLUDE_RODATA` is empty, and the unowned `.data`,
`.sdata` and `.bss` pieces don't exist, so nothing defines them.

`fe/ovstatehud.cpp`, for example, has `extern const cOVStateHUD1P::tHUDDef gHUD1P[kHUD_Num];`, and the only thing that
supplies it is `INCLUDE_RODATA("fe/all_in_one_fe2", gHUD1P);`.

SSX Universe fills the gap itself today: a script reads the values out of the executable at build time, and a private
file of hand-written definitions covers what the script can't. Both go away once the decomp defines the data.

## What is missing

659 variables, listed in the CSV by unit, name, section and address (no values):

| Kind | Count | What it takes |
| --- | --- | --- |
| Zero at start (`.bss`, `.sbss` and a few others) | 228 | A plain definition. No values needed. |
| Strings | 367 | A literal where the string is used, or a named array where retail had one. |
| Tables and single values | 48 | A typed definition with its initialiser. |
| Tables that point at strings, functions or other data | 16 | The same, once what they point at is defined. |

400 of them still have a `D_` name. They needn't be named first.

The biggest units: `decoder/ps2/gethdr` (79), `fe/ovstatehud` (50), `fe/ovstatepause` (40), `fe/festateruleselect` (38),
`fe/festaterewards` (35), `fe/ovstaterewardslist` (30), `ai/rider` (25), `fe/felocale` (20).

How far to trust the list:

- It comes from what SSX Universe generates for the older commit `04fa0c97`, minus 66 names that are no longer in the
  source. Data that newer commits declare without defining isn't on it.
- 9 rows are marked `maybe`: a definition by that name was found, but it may be another variable.
- The unit is where SSX Universe puts the definition now, which isn't always the unit that owns it. Check with the
  link order.

So step 1 replaces the list with a real check.

## The work

### 1. A check that says what is undefined

Add a script (say `scripts/undefined_data.py`) that runs `nm` over every `obj/current` object and prints each symbol
that one of them needs and none defines, with the units that use it. Leave out, by a list kept in the repository:

- the Sony SDK, libc and libgcc;
- symbols the linker script makes, such as `_gp`;
- VU microcode labels (`.vutext`);
- functions kept as hand-written assembly.

Have it report a name defined in two objects as well (except `.gnu.linkonce` copies): a native linker refuses those.

Everything below is done when this prints nothing.

### 2. The variables that start at zero

They hold no game data, so they are the quickest gain. Define each in the unit that owns it, outside `SKIP_ASM` guards
where the matching link allows it.

- Use the full type and the full size. Where the source declares only part of a structure, complete it first:
  `layer_data` in `decoder/ps2/gethdr` declares 0x440 of 0xA40 bytes.
- `scripts/unit_link_place.py` already places compiled `.bss` and `.sbss` for linked units.

### 3. The strings

- Where retail had a literal, write the literal at its use and drop the `extern const char D_...[]`. This is what most
  matched functions already do.
- Where retail loads it by absolute address, it was a global array (`docs/data_sections.md` says so for
  `fe/festaterewards`). Define the array.
- **Don't leave such an array only inside `#ifndef SKIP_ASM`**: then the C++ build has the use without the definition.
- Strings used from inline functions in headers (`fe/debugfe.h`, `fe/ovstateeventresults.h`) work best as literals.

### 4. The tables and values

Define each with its real type, in the unit that owns it, as the units that own their `.data` already do. Do the 48 plain
ones first, then the 16 with pointers in them.

- Write pointers as names (`&cSSXAudio::HandleWind`, a string literal), never as addresses.
- Use types, not bytes. `D_00481478` in `path/pathsys` is one `char` array that holds several strings and other data,
  which the code reaches as `D_00481478 + 0xA0`. Split such blocks up: any address kept in them as bytes is wrong in
  every build but the PS2's.
- Write bit-field structures (`cBEPlayerDB`) and pointers to members with their own types.

### 5. One declaration for each variable

A native compiler and linker are stricter than GCC 2.95 with `extern`:

- Declare each variable in one header that its defining unit includes as well, so that a wrong type or size is an error.
- Replace names for the middle of another object with the object and an offset. `D_004D5140` is inside a `t2Vector`
  array, for one. SSX Universe's report has about 300 names whose declaration and definition differ in type, and most
  look like this kind.
- Keep `const` the same in both places. In C++ a `const` definition without a visible `extern` is private to its unit.

### 6. Keep it that way

Run the check from step 1 together with `scripts/verify_build.sh`, and in the pre-commit hook if it is quick enough.
Update the roadmap in `AGENTS.md`: its asm extractor then only has to supply libraries and hand-written assembly.

## How each batch is checked

1. `scripts/verify_build.sh` prints `IDENTICAL`. For a unit that links from C++, that also proves its values.
2. For a unit that doesn't link from C++ yet, compare the compiled object's data with retail's bytes. The full link
   takes such a unit's data from the executable, so `IDENTICAL` says nothing about the new definitions.
3. The count from step 1 goes down, and no name is defined twice.

## What SSX Universe doesn't need

- **Every function matching.** Functions marked `equivalent` are fine. Any whose C++ does something else than retail
  are worth listing.
- **Sony's SDK, libc, libgcc and the VU microcode.** SSX Universe has replacements.
- **The PAL versions.**
- **64-bit fixes.** Those stay in SSX Universe's own patch.

## A decision for the owner

Steps 3 and 4 put the game's strings and tables in the decomp's source. The decomp already does this for many units, so
this carries on what it does. It matters more if the repository, which is private now, is ever made public. Steps 1, 2
and 5 add no game data either way.

## Handing over

Tell SSX Universe the commit where the check prints nothing and `verify_build.sh` says `IDENTICAL`. A half-way commit is
useful too, for example after step 2: the script on our side skips whatever the decomp defines by then.
