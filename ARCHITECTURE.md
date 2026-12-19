# Native project structure

- `CrownGame.h/.cpp`: phase flow, hero/monster/defender actors, health, waves, economy, party and recruitment.
- `CrownCombat.cpp`: directional swept dodge, resolve, charged Nova, healing and hostile projectiles.
- `CrownPlacement.cpp`: drag state, cell validation, atomic reserve purchases and unit relocation.
- `CrownWorld.cpp` and `CrownArt.h`: authored mesh placement, instancing, lighting, dungeon cutaways and sanctuary layout.
- `CrownFrontier.cpp`: garrison slots and sanctuary camera/survey.
- `CrownModels.cpp`: imported character meshes, animation selection and creature adaptation.
- `CrownHUD.cpp`: menu, party setup, recruitment, world labels and ability/deployment interface.
- `CrownDirection.cpp` manages portrait lighting, the focus plane, camera grading, firelight and visibility of the active set.
- `CrownCombatTrails.cpp` batches attack, spell and dodge visuals on one transient hero component. The damage logic runs independently of rendering.
- `CrownGallery.cpp` provides the optional scripted screenshot tour used during development.
- `CrownAudio.cpp`: synthesized ambient sound; short cues live in the game mode.
- `CrownSmokeTests.cpp`: behavior and full-loop integration tests.

The map is a minimal boot map. Play constructs the environment in C++ using the assets under Content; no Blueprint setup is required. To change the authored layout, edit CrownWorld.cpp. Combat values are exposed in the actor declarations where practical. New levels can reuse these actors while replacing the runtime layout builder.

The project is a standalone fork of the earlier Last Bastion prototype. It has its own native module, target names, project ID, configuration and packaged application. The current project runs independently of older builds.

## Third-person dungeon

`CrownDungeonCamera.cpp` handles the shoulder camera, wall sweeps, and switching between captured mouse input and the strategy cursor. `CrownWorld.cpp` assembles the three rooms from existing modular meshes and the imported Poly Haven assets. `CrownFabMesh.cpp` looks up installed optional Fab meshes and animation sequences while the game actors retain control of movement and damage.
