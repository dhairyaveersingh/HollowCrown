# Hollow Crown validation

The current Unreal 5.8.4 C++ editor module was built and tested on the Apple Silicon Mac. The latest results are in `Gameplay-Test-Results.txt`. The Mac launcher was also exercised in offscreen Metal game mode with sound disabled.

Install all [seven Fab packs](README.md#getting-started) before running this suite. The test results include checks for specific character skins and clips.

## Automated behavior suite

The current suite reports **129 checks, 0 failures**. It runs production methods in a real Unreal world after physics initialization, with deterministic simulation time. The summary is authoritative; macOS game process exit status alone may not propagate failures.

Coverage includes

- The live title and class portraits, sword combo clips, room visibility, arched doorway cutaways and the tavern perspective camera.

- Elevated perspective framing and camera retraction at a crypt wall.
- Three-member party setup, valid class selection, stable identities and duplicate-launch rejection.
- Companion pursuit, doorway navigation, target selection, tank aggro, real health damage and permanent deaths.
- Windup visibility, dodgeable melee range, walls blocking damage, boss area attacks, enrage and exit locks.
- Surviving companions transferring to reserve with health and identity intact.
- Tavern inspection before recruitment, shared currency, insufficient funds and phase restrictions.
- The Pale Regent enters the final assault once, marks a dodgeable slam, and counts toward victory.
- Exactly two fixed fortifications with capacities three and six; mixed garrisons and distinct slots.
- Free ground-cell placement, occupied/outside-cell rejection, cancelling placement state and moving units without healing or duplicate charges.
- Moving ranged defenders between structures, full-drop refunds, reinforcement, collapse casualties and rebuilding with a new crew.
- Group spawning across the north edge, straight advancement, melee blocking/retaliation, tank capacity and cannon splash.
- Dungeon and siege troops share the Barghest skeletal mesh and idle, run and bite clips; armored siege troops retain their increased size and health.
- Mage and fighter companions use the installed Paragon Chronos and Dragonlord skins with compatible idle, movement and combat clips; the mage actually plays its casting clip during the attack cooldown.
- Mage and fighter skins match across dungeon companions, tavern visitors and siege defenders.
- Swept dodge movement, resolve spending, damage invulnerability, wall collision and movement direction taking priority over sword aim.
- Charged Nova damage/cooldown, single spending on release and wall-blocked area damage.
- Limited party healing, no wasted flask on a healthy party, cooldown and real enemy spell-bolt damage.
- A playable commander who can take damage during the siege.
- Full dungeon traversal and boss defeat using actual combat; all three siege waves cleared using actual defender and commander attacks with the normal resource budget.
- Commander/gate defeat, clean restart and roster/boss reset.

The suite invokes gameplay and placement methods directly. Its automated checks are not a claim that physical mouse gestures were synthesized or that subjective enjoyment is proven. The visual checks use scripted in-engine preview positions. They do not cover a full manual playthrough, audio playback or a fresh standalone package.

## Rendering and asset setup

Unreal rendered the campaign menu, Regent chamber, tavern, returning Regent on the causeway, and city survey with their respective cameras. The project uses the installed Greystone, Sparrow, Terra, Barghest and Sevarog meshes with their compatible animation clips. The mage uses Sevarog's Chronos skin and the fighter uses Greystone's Dragonlord skin.

Chronos and Dragonlord clothing follows the skeletal animation without a separate cloth simulation. This avoids an empty cloth-buffer assertion observed with the legacy skins on the Mac renderer. Both the tavern lineup and an active siege wave rendered in Metal. Legacy Orion_Proto_Retarget editor rig warnings appeared for Terra and Sparrow. Their skeletal meshes and animation sequences loaded.

Run `Scripts/TestMac.command` to repeat the editor checks. The command rebuilds the module and regenerates intermediate files. The separate `-CrownGallery` preview is documented in README.md.

The scene package checker validates paths before a future cook. `Config/DefaultEditor.ini` lists the chosen clips and scene packages under `AlwaysCookMaps`. `Config/DefaultGame.ini` includes selected character and fallback folders. A new packaged export was intentionally omitted to keep disk usage low.
