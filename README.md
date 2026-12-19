# HOLLOW CROWN — The Last Sanctuary

The Warden awakens inside a defense game they once cleared, in command of a frontier fortress marked for ruin. Descend into the Sunken Choir with two companions, recover embers, and return to raise a company. Defeat the Pale Regent in the crypt and face its return during the final siege.

![The Warden at the title screen](Previews/title.png)

**Unreal Engine 5.8.4 · C++ · Single player**  
[Controls](#action-combat) · [Siege and recruitment](#sanctuary-recruitment-and-siege) · [Architecture](ARCHITECTURE.md) · [Test results](TESTING.md) · [Asset credits](ASSET-CREDITS.md)

| The Sunken Choir | The Last Lantern | The final siege |
| --- | --- | --- |
| [![The Pale Regent in the crypt](Previews/boss.png)](Previews/boss.png) | [![Choosing a recruit](Previews/tavern.png)](Previews/tavern.png) | [![Defending the city](Previews/regent.png)](Previews/regent.png) |

[Party selection](Previews/party.png) · [Fortress overview](Previews/survey.png)

## Getting started

This source release includes the native game, entry map, CC0 art, build scripts and tests. **Install the seven Fab packs below to reproduce the screenshots and run the complete test suite.** Without them, some characters use fallback models, architecture and effects are missing, and asset checks fail. The screenshots show the fully configured game.

1. Clone the project with `git clone https://github.com/dhairyaveersingh/HollowCrown.git`. Install Unreal Engine 5.8 and a compatible C++ toolchain. The tested configuration uses Apple Silicon, UE 5.8.4 and Xcode with its Metal Toolchain component.
2. Open `HollowCrown.uproject` and build the editor module when prompted. Add the packs from your own Fab library using [Unreal's Fab window](https://dev.epicgames.com/documentation/en-us/unreal-engine/fab-window-in-unreal-engine) or the Epic Games Launcher. Keep the original folders under `Content/`. Access and pricing depend on the listings and your account.
3. Once imports finish, run `python3 Scripts/ScenePackages.py` from the project root to check the scene and animation paths. Restart the editor and press **Play**. The entry map looks empty before play because C++ assembles the game world at runtime.
4. On Mac you can also run `Scripts/LaunchMac.command` directly. Set `UNREAL_ENGINE_ROOT` if the engine is installed outside the default location.

| Pack | Folder under `Content/` | Used for |
| --- | --- | --- |
| [Medieval Dungeon](https://www.fab.com/listings/c13bd0dc-ac4d-4595-b284-f81386b2e6ef) | `MedievalDungeon` | Stonework, furniture and fire |
| [Soul: Cave](https://www.fab.com/listings/75f42402-40bb-4a1b-b557-18e2c9604273) | `SoulCave` | Cavern, water and terrain |
| [Paragon: Greystone](https://www.fab.com/listings/122fd7bf-6f12-4304-a930-cccbbacdaebc) | `ParagonGreystone` | Warden and Rowan |
| [Paragon: Sparrow](https://www.fab.com/listings/7d76ddf0-d9ce-4d00-939e-d72793534d01) | `ParagonSparrow` | Lark |
| [Paragon: Terra](https://www.fab.com/listings/5ea6bcb6-e43e-4bbe-813f-c19d8c907565) | `ParagonTerra` | Bram |
| [Paragon: Sevarog](https://www.fab.com/listings/a4882b5e-cfad-4830-a3dd-46a6c31a79b2) | `ParagonSevarog` | Iona and the Pale Regent |
| [Quadruped Fantasy Creatures](https://www.fab.com/listings/52d686b6-1180-4f26-901f-ce3c69a14767) | `QuadrapedCreatures` | Barghest mesh and animations for the Hollowbound |

The spelling `QuadrapedCreatures` matches the imported folder. Open the Output Log and filter for `CROWN_FAB_MODEL` to inspect the models and clips loaded. If a character path differs, use **Copy Reference** in the Content Browser and update the corresponding entry under `[HollowCrown.FabCharacters]` in [DefaultGame.ini](Config/DefaultGame.ini).

## Start a run

Press **Space** to begin, choose two companion classes, then press Space again to enter the Sunken Choir. Click a class to assign it and see its live portrait. The gold slot marker moves to the next companion. Click a slot or press Tab to change it. The two starting companions are free. The Warden is always player-controlled; companions follow and fight automatically. The party has exactly three members. Fallen companions stay dead for the run, and surviving companions become reserves at the sanctuary with their wounds retained.

## Action combat

| Input | Action |
|---|---|
| WASD | Move the Warden in the dungeon and during sanctuary preparation/assaults |
| Mouse | Orbit the dungeon camera. In the siege, aim with the cursor. |
| Mouse wheel | Zoom in or out during exploration and the siege. |
| Hold left button | Chain sword attacks toward the camera’s heading in the dungeon. Every third hit is a stronger stagger finisher. |
| Space or right mouse | Dodge in the movement direction; costs 28 resolve and briefly prevents damage |
| Hold Q, release | Charge Cinder Nova, then release an area burst; costs 45 resolve |
| F | Use a Dawnsap flask to heal the Warden; in the dungeon, also heals living companions |
| E | Use the northern portal after the Regent dies |
| Escape | Cancel placement, close tavern/survey, or pause |
| M | Toggle sound |
| R | Restart from pause, defeat or victory |

Resolve regenerates at 23 per second. A full Nova charge takes 1.2 seconds, deals 72 damage within 370 cm and staggers ordinary enemies; a quick release trades damage and range for speed. Nova has a 5.5-second cooldown. Solid walls block its damage. Dodges sweep against collision and cannot pass through walls. Movement input takes priority over sword aim for the dodge direction, so you can retreat while attacking.

Dawnsap heals the Warden by 45 and living dungeon companions by 40. You have two flasks for the whole run and an eight-second use cooldown. Using a flask on a fully healthy party spends nothing. Healing never revives a fallen companion.

The lower-left dungeon HUD shows each party member’s health and skill cooldowns. Enemy melee circles warn of strikes. Step or dodge out, or interrupt ordinary enemies with Nova or a sword finisher. Hexcasters launch visible bolts that can be dodged and are blocked by stone. The Pale Regent has a broad swipe and becomes faster below half health. Killing the Regent unlocks the exit. The Warden recovers to full health before the siege; remaining flask charges carry over.

## Sanctuary recruitment and siege

During preparation, open **The Last Lantern** with T or the Tavern button. Click one of the four 3D characters to inspect abilities, then click Recruit or press Enter. T or Escape returns to the causeway. Recruitment and fortification use the same embers recovered in the dungeon.

| Class | Cost | Role |
|---|---:|---|
| Archer | 40 | Quick single-target ranged attacks; deploy on a defense structure |
| Mage | 60 | Slower area magic; deploy on a defense structure |
| Fighter | 35 | Aggressive melee, blocks one attacker; deploy on open ground |
| Tank | 50 | Durable melee, blocks three attackers; deploy on open ground |
| Cannon crew | 75 | Heavy splash damage; build directly by dragging its card onto a structure |

Drag a reserve card from the bottom HUD and release on a compatible target. The **North Watch holds three** ranged units/cannons; the **sanctuary wall holds six**. Fighters and tanks can occupy any free causeway cell. A green preview marks a valid drop. Invalid, full or occupied drops spend nothing. Right click cancels. Click structures to select them; drag deployed units to reposition them between assaults. Their identity and health remain intact.

Fortify costs 35 embers and grants the selected occupied structure +80 durability and +60% garrison damage, once. North Watch starts at 260 durability; sanctuary wall at 420. A collapse kills every stationed character and cannon crew. A replacement crew rebuilds a fallen structure without a separate construction fee. Ground-unit deaths also remain permanent for the run.

Press the Begin Assault button or Space to start each wave. The same Barghest Hollowbound encountered in the dungeon enter in groups across the north edge and advance directly down the causeway, using their shared idle, run and bite animations. Armored troops are larger, tougher variants. They engage melee blockers, the Warden, and fortifications. Reaching the city damages its integrity. **You control the Warden during the siege**, using the same sword, dodge, Nova and healing mechanics to support the placed company. The first two victories each award 30 embers. The Pale Regent returns behind the raiders in the third assault. Pull the Warden and nearby melee units away from the marked hammer strike, and stop the Regent before it reaches the gate. Banish it and clear the remaining raiders to win.

Arrow keys pan the sanctuary camera; the mouse wheel zooms. O opens a sanctuary survey between assaults. The survey and tavern block wave starts.

## Visual direction and scope

Live portraits share the crypt’s stonework and lighting. The orbit camera gives both companions room, cuts away overhead arches near the party and subtly widens for a dodge. Three sword clips, light bursts and colored trails distinguish the combo, Nova and enemy attacks. The Sunken Choir moves from an old supply vault through a flooded breach to a funerary chamber. On the surface, North Watch guards a stone road leading to a populated walled sanctuary. The Last Lantern provides a warm counterpart to the moonlit defenses.

The short campaign is inspired by the doomed frontier command and responsibility for the lives of the garrison in [Tyrant of the Tower Defense Game](https://www.tappytoon.com/en/book/tyrant-of-the-tower-defense-game). Hollow Crown has its own characters and settings. Asset sources are listed in ASSET-CREDITS.md.

## Edit and build

Open **HollowCrown.uproject** in Unreal Engine **5.8.4**. The scene is assembled by native C++ when Play begins; the minimal map is intentional. Assets are editable under `Content/Kit` and `Content/Art`. The bundled CC0 source files and licenses are in `AssetSources`. When reimporting, point Unreal to those files. Machine-specific import paths have been removed.

- `Scripts/LaunchMac.command` starts the editable demo. An up-to-date module can run after cleaning the build cache.
- `python3 Scripts/ScenePackages.py` checks the environment package list. Run it with `--update` after adding or removing scenery references in C++.
- The demo uses existing project assets and a single entry map. Cooking includes selected scene meshes and effects plus their dependencies. The source packs remain available for editing.
- `Scripts/TestMac.command` builds and runs the behavior/integration suite. Read the `CROWN_TEST_RESULT` line; macOS game exit codes alone may not reflect failures.
- `Scripts/PackageMac.command` builds, cooks and stages the complete Mac app at `Saved/StagedBuilds/Mac/HollowCrown.app`, using a compressed asset payload.
- `Scripts/BuildWindows.bat` is provided for a Windows host with Unreal 5.8 and the supported Visual Studio toolchain. A Windows executable is not included or claimed as tested.
- Set `UNREAL_ENGINE_ROOT` if Unreal is installed elsewhere.

The Mac source build requires Xcode's Metal Toolchain component. The first Editor play session may prepare shaders for newly installed assets. Renderer budgets use software Lumen, a moderate volumetric grid and instanced architecture; no hardware ray tracing is required.

Developer preview flags: `-CrownDungeonEntryPreview`, `-CrownSanctumPreview`, `-CrownDungeonPreview`, `-CrownCompanyPreview`, `-CrownTavernPreview`, `-CrownOverworldPreview`. Add `-CrownHordePreview` for the first assault or `-CrownLastAssaultPreview` for the returning Regent. `-CrownCapture=Name.png -CrownCaptureDelay=6` captures a delayed image. Preview flags provide staged test setups; ordinary launches use the main menu and normal economy.


## Reviewing the game on Mac

To capture the current title, companion selection, combat, tavern, city and siege from one launch, run the following command from the project directory. Choose an empty folder for the screenshots. This uses the development preview setup and ends automatically.

```sh
Scripts/LaunchMac.command -RenderOffscreen -nosound -unattended -benchmark -fps=30 -seconds=24 -CrownGallery=/private/tmp/CrownReview
```

The scripted review sets party positions, currency and wave state for consistent framing. Ordinary play starts at the title and uses the normal rules.
