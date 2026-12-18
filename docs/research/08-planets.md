## Planets, terrain and plants

This part of Spore is the planet itself: the sphere of ground, water and air that the creature, tribe, civilization and space stages all play on, the species and plants placed on it, and the per-planet records the space game keeps. The decompiled source shows many read-only queries (height, water depth, surface position, wind), several writers (species lists, tech level, terraform tuning, terrain edits), and a set of messages and property lists a mod could listen to or replace. Modders could use it for scripted missions that depend on where the ground and water are, for planets that start with different species, tribes and weather, and for reacting to terraforming and artifacts. Nearly all of it is untested in the running game; the notes under each capability say which parts were read in code and which were judged from names alone.

### Best first

- **Height, normal and ray pick on a planet** (`cTerrainMapSet::GetHeightAt`, 0x00f927c0): high value, easy, verified in code; the base query for placing anything on the ground.
- **Water depth, water height, radius and diameter** (`cPlanetModel::GetWaterDepth`, 0x00b7e430, and 0x00b7ef70): easy and verified in code; tells a script whether a point is underwater and how deep.
- **Add or replace species on a planet that already exists** (`cPlanet::AddPlantSpecies`, 0x00c73270, and `ReplaceAnimalSpecies`, 0x00c74730): high value, easy, verified in code; goes beyond `planets.populate`, which only acts on planets set up afterwards. The checked path stops at 9 species.
- **Surface point from a direction, nearest water** (`cPlanetModel::DirectionToSurfacePosition`, 0x00b815a0, `FindClosestWater`, 0x00b8bb70): easy; the first is verified in code.
- **Terraform and water tuning globals** (`UpdateTerrainTerraformTuning`, 0x00fc23b0): verified in code; lava, ice, water and atmosphere thresholds sit in plain globals, so one hook or one property-list edit changes how every planet is scored.
- **Terrain geometry and background-map messages** (`cTerrainSphere::HandleMessage`, 0x00fa9300): the message ids are confirmed in code; a script could refresh its own state when the ground changes.
- **Planet type, tech level and tech-level change** (`cPlanet::GetPlanetType`, 0x00c70880, `SetPlanetTechLevel`, 0x00c706d0): easy to medium; tech level is a progression lever for scripted games.
- **Weather on and off** (`cWeatherManager::SetWeatherOn`, 0x00fc3f00): easy, verified in code; one call switches weather for a scene.
- **Scanned-species state per planet** (`cPlanet::IsSpeciesScanned`, 0x00c73f10): easy; reading works, but the setter may not write (see the capability).
- **Spawn a planetary artifact** (`cSPSimPlanetHighLOD::SpawnArtifact`, 0x00ff5d20): medium; the body was read and shows what it creates.

### Ground height, water and surface queries

These are read-only questions about where the ground and water are. They are the cheapest part of this area to expose, because each is a short function that takes a position and returns a number or a point.

**Height, normal and direction queries on planet maps**

- What the game does: cTerrainMapSet::GetHeightAt takes a direction vector, picks the cube face from the largest-magnitude component, samples map 0 (u16 height) bilinearly and returns height * mMaxHeight + mRadius, i.e. the distance from the planet centre, or mRadius when there is no map. GetNormalAt samples the normal map the same way. PickHeightMap ray-casts against the height map. The others convert between directions and surface positions.
- What a mod could do: Ask the ground height and slope under any point on a planet (for placing objects, spawning, or checking water), and do a ray pick against the terrain for a mouse click. This is the main query a mod needs for terrain.
- Suggested Luau API: `game.planet.heightAt(pos) / game.planet.normalAt(pos) / game.planet.raycast(origin, dir)`
- Value / difficulty: high / easy
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 6 equivalent, 1 exact. Verified GetHeightAt against the body. Normal and ray pick functions not read. Subtract the water radius (waterHeight*maxHeight+radius) to get depth. Not tried in game. Review note: Read GetHeightAt: face selection and scale confirmed; corrected data (returns radius, 0x8000 is for height ranges only).
- Data and ids: mMaps[0] is the height map (u16), mMaps[1] normals. GetHeightAt returns an absolute radius (map float * mMaxHeight + mRadius), not a height above sea level. The 0x8000 offset belongs to GetHeightRange (min/max per tile), not to GetHeightAt.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainMapSet::GetHeightAt` | 0x00f927c0 | 0x00f92760 | equivalent | src/game/SPTerrain/SPTerrainMapSet.cpp:139 |
| `cTerrainMapSet::GetNormalAt` | 0x00f92c20 | 0x00f92bc0 | exact | src/game/SPTerrain/SPTerrainMapSet.cpp:268 |
| `PickHeightMap` | 0x00f8e6c0 | 0x00f8e660 | equivalent | src/game/SPTerrain/SPTerrainMap.cpp:2137 |
| `IntersectRaySphere` | 0x00f884a0 | 0x00f88440 | equivalent | src/game/SPTerrain/SPTerrainMap.cpp:1811 |
| `Direction4fToDirection4c` | 0x00f87c10 | 0x00f87bb0 | equivalent | src/game/SPTerrain/SPTerrainMap.cpp:1658 |
| `cTerrainSphere::DirectionToSurfacePosition` | 0x00f98800 | 0x00f987a0 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:5158 |
| `cTerrainMap<unsigned int>::GetFloat` | 0x00f88650 | 0x00f885f0 | equivalent | - |

**Planet water depth and diameter (GetNormal is a stub)**

- What the game does: cPlanetModel water depth (FUN_00b7e430) returns waterHeight*maxHeight+radius minus GetHeightAt(point); with clamp set a non-positive result becomes 0. The diameter function (FUN_00b7e500) returns twice the map radius, or 1000 when there is no map (radius 500). The function named GetNormal (FUN_00b7e3b0) just calls ComputeHeight on the map and returns its first argument; it is not a normal query.
- What a mod could do: Ask how deep the water is under a creature, check whether a point is underwater, or get the planet size for camera or spawn distances.
- Suggested Luau API: `game.planet.waterDepth(x,y,z) and game.planet.diameter()`
- Value / difficulty: medium / easy
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 3 exact. Read all three bodies. The normal claim is dropped. Water depth is positive when the water surface is above the terrain and both terms are radii from the centre. Not tried in game. Review note: Read all three: depth and diameter formulas confirmed; GetNormal does not compute a normal, so it was removed from the claim.
- Data and ids: terrain map fields mWaterHeight, mMaxHeight, mRadius; default radius 500

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanetModel::GetNormal` | 0x00b7e3b0 | 0x00b7e500 | exact | src/game/SPGonzago/_at_00b7daf0_b.cpp:62 |
| `cPlanetModel::GetWaterDepth` | 0x00b7e430 | 0x00b7e580 | exact | src/game/SPGonzago/_at_00b7daf0_b.cpp:68 |
| `(unnamed)` | 0x00b7e500 | 0x00b7e650 | exact | src/game/SPGonzago/_at_00b7daf0_b.cpp:80 |

**Planet radius, water height and altitude queries**

- What the game does: GetRadiusAt returns terrain height at a point on the sphere (or a default 500 if there is no map). GetWaterHeight returns water level from the map set. GetMinAltitude returns the map radius or 500. GetAverageRadius is also present.
- What a mod could do: Place objects at the right height, test whether a point is underwater, or compute surface altitude for spawns.
- Suggested Luau API: `game.planet.radiusAt(pos) ; game.planet.waterHeight()`
- Value / difficulty: medium / easy
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 2 exact, 1 equivalent. Read-only queries. Not tried in the game. Review note: Read GetRadiusAt: it returns the map GetHeightAt (distance from centre), else the map radius or 500.
- Data and ids: Map set fields mWaterHeight, mMaxHeight, mRadius.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanetModel::GetRadiusAt` | 0x00b7ef70 | 0x00b7f0c0 | exact | src/game/SPGonzago/SPPlanetModel.cpp:2157 |
| `cPlanetModel::GetWaterHeight` | 0x00b7e390 | 0x00b7e4e0 | exact | src/game/SPGonzago/SPPlanetModel.cpp:4649 |
| `cPlanetModel::GetAverageRadius` | 0x00b7e840 | 0x00b7e990 | equivalent | - |

**Surface, direction and water raycasts**

- What the game does: DirectionToSurfacePosition converts a direction to a point on the surface. FindClosestWater raycasts from an origin in a direction and returns the first water hit. DistanceBetweenPoints and RandomDirection3 help placement. BuildSurfaceOrientation builds a surface frame.
- What a mod could do: Find the nearest water for a creature or building, drop something on the surface along a direction, or compute an up vector for placement.
- Suggested Luau API: `game.planet.surfaceFromDirection(dir) ; game.planet.nearestWater(origin, dir)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 3 exact, 2 equivalent. Needs a current planet model; the caller must pass valid positions. Not tried in the game. Review note: Read DirectionToSurfacePosition: normalises the direction and scales it by GetRadiusAt; other functions not read.
- Data and ids: Uses the planet model's terrain sphere. Positions are float3.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanetModel::DirectionToSurfacePosition` | 0x00b815a0 | 0x00b816f0 | exact | src/game/SPGonzago/SPPlanetModel.cpp:2899 |
| `cPlanetModel::FindClosestWater` | 0x00b8bb70 | 0x00b8bcc0 | exact | src/game/SPGonzago/SPPlanetModel.cpp:4594 |
| `cPlanetModel::BuildSurfaceOrientation` | 0x00b7f190 | 0x00b7f2e0 | exact | src/game/SPGonzago/SPPlanetModel.cpp:4633 |
| `cPlanetModel::DistanceBetweenPoints` | 0x00b81470 | 0x00b815c0 | equivalent | src/game/SPGonzago/SPPlanetModel.cpp:2872 |
| `RandomDirection3` | 0x00b7e560 | 0x00b7e6b0 | equivalent | - |

**Place or sweep an object onto the planet surface**

- What the game does: PlaceObjectOnSurface positions a space object on the planet and sets its orientation. The orientation mode picks the planet's surface normal orientation (mode 3) or a pitched surface orientation (mode 2), using the object's bounding radius, and can use the centre distance. SweepShapeOnSurface does the same for a swept box (extents and orientation).
- What a mod could do: Drop a building or creature onto the ground at a point and align it to the slope, or check where a swept box would land.
- Suggested Luau API: `ribosome.planet.placeOnSurface(obj, x, z, {orient='normal'|'pitched'})`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 equivalent. Only the two named orientation modes were read, and the rest of the body of SweepShapeOnSurface was not checked. Not tried in the game.
- Data and ids: orientation mode values 2 and 3 handled here (others not read); planet model from PlanetModel_s00b5_2690()

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b52690 | 0x00b52760 | equivalent | src/game/SPGonzago/_at_00b50000.cpp:3047 |
| `(unnamed)` | 0x00b52e00 | 0x00b52ed0 | equivalent | src/game/SPGonzago/_at_00b50000.cpp:3158 |

**Cube-face cell neighbours, direction maths and water-aware distance**

- What the game does: FUN_00ac12f0 returns the eight neighbours of a packed cell word (face, y, x), wrapping across cube faces. The 00ac1510 function gives a unit direction on a cube face for cell (x, y). 00ac1610 and 00ac1dc0 test whether two directions fall in the same terrain cell. 00ac1970 gives a water-aware distance from a to b and returns FLT_MAX when b is under the water surface. 00ac2200 is a penalty for a direction outside a distance band.
- What a mod could do: Work out which terrain cells are next to a creature, measure distance on a planet that respects water, or build custom pathing on the planet grid.
- Suggested Luau API: `planet.cellNeighbours(cell) ; planet.waterDistance(a, b)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 5 equivalent, 1 exact. Constants like 7.04 are from the code and not checked in game. Used by creature movement or only by the planet tools is unknown. Not tried in game.
- Data and ids: Cell word layout face<<17 | y<<8 | x. Distance 7.04 in the same-cell test.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00ac12f0 | 0x00ac1240 | equivalent | src/game/SPGonzago/_at_00ac12f0_b.cpp:80 |
| `(unnamed)` | 0x00ac1510 | 0x00ac1460 | equivalent | src/game/SPGonzago/_at_00ac12f0_b.cpp:100 |
| `(unnamed)` | 0x00ac1610 | 0x00ac1560 | equivalent | src/game/SPGonzago/_at_00ac12f0_b.cpp:108 |
| `(unnamed)` | 0x00ac1970 | 0x00ac18c0 | exact | src/game/SPGonzago/_at_00ac12f0_b.cpp:113 |
| `(unnamed)` | 0x00ac1dc0 | 0x00ac1d10 | equivalent | src/game/SPGonzago/_at_00ac12f0_b.cpp:119 |
| `(unnamed)` | 0x00ac2200 | 0x00ac2150 | equivalent | src/game/SPGonzago/_at_00ac12f0_b.cpp:155 |

**Planet cube-grid height, cell and region queries**

- What the game does: cCubeGrid stores a cube-sphere grid of cells per face. CheckCell and GetHeight read a cell's status and height. GetCellDir turns a cell into a direction vector. GrowRegion grows a connected region from a seed cell. MarkSphere marks all cells inside a radius around a direction (complete-not-exact). TerrainGrid::RingSearch and FaceSample search rings and face samples for a valid cell within distance limits, and FaceDistance measures distance across faces.
- What a mod could do: Query terrain height or a valid cell near a point, find free cells for placement, or mark a region on the planet grid.
- Suggested Luau API: `game.planet.heightAt(pos) ; game.planet.validCellNear(pos, radius)`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 4 exact, 3 equivalent, 1 complete-not-exact. Grid units are from code only. Height scale not confirmed.
- Data and ids: Face count 6, grid size 0x80 per face in SetupPlanetSpots; height and direction values

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b91750 | 0x00b918a0 | exact | src/game/SPGonzago/_at_00b90000.cpp:2366 |
| `(unnamed)` | 0x00b917b0 | 0x00b91900 | exact | src/game/SPGonzago/_at_00b90000.cpp:2377 |
| `(unnamed)` | 0x00b91810 | 0x00b91960 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:2387 |
| `(unnamed)` | 0x00b920b0 | 0x00b92200 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:2502 |
| `(unnamed)` | 0x00b91320 | 0x00b91470 | complete-not-exact | src/game/SPGonzago/_at_00b90000.cpp:2299 |
| `(unnamed)` | 0x00b95630 | 0x00b95780 | exact | src/game/SPGonzago/_at_00b90000.cpp:3572 |
| `(unnamed)` | 0x00b95900 | 0x00b95a50 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:3606 |
| `(unnamed)` | 0x00b95d50 | 0x00b95ea0 | exact | src/game/SPGonzago/_at_00b90000.cpp:3656 |

**Continent map**

- What the game does: RefreshContinentMap recomputes the continent map when a dirty flag is set. GetContinent returns the continent for a position.
- What a mod could do: Ask which continent a point is on, for region-based missions or event triggers.
- Suggested Luau API: `game.planet.continentAt(pos)`
- Value / difficulty: low / easy
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact, 1 equivalent. Not tried in the game.
- Data and ids: Dirty flag mContinentMapDirty.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanetModel::RefreshContinentMap` | 0x00b88420 | 0x00b88570 | exact | src/game/SPGonzago/SPPlanetModel.cpp:3990 |
| `cPlanetModel::GetContinent` | 0x00b88590 | 0x00b886e0 | equivalent | src/game/SPGonzago/SPPlanetModel.cpp:4036 |

**Segment, polygon and sphere contact helpers for planet models**

- What the game does: Match slice s00b3dfa0 has segment-to-segment and segment-to-polygon closest points, sphere contact, surface orientation helpers, and ThisObj::Refresh. Signature-level only in this pass.
- What a mod could do: Place objects on a planet surface facing outward, or test contact against a planet model.
- Suggested Luau API: `planet.surfaceFrame(pos) ; planet.closestPoint(seg)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 3 exact. Bodies of these three functions were not read; only the header comment was. Not tried in game.
- Data and ids: Header says the module is most likely SPPlanetModel.obj.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b3e5e0 | 0x00b3e6e0 | exact | match/slices/s00b3dfa0/s00b3dfa0.cpp |
| `(unnamed)` | 0x00b3e800 | 0x00b3e900 | exact | match/slices/s00b3dfa0/s00b3dfa0.cpp |
| `(unnamed)` | 0x00b3e810 | 0x00b3e910 | exact | match/slices/s00b3dfa0/s00b3dfa0.cpp |

**Terrain cube owner and query: sub count, cube color, scale, distance, and height applied to a transform**

- What the game does: CubeOwner counts sub-cubes (CountSubs, CountSubsEffect). CCubeQuery answers questions about one cube: QueryD (a distance along a direction), GetCubeUV, GetColorA, GetColorB, GetScaledColor, and QueryScaleA. cTerrainProbe::distance returns the distance from a position to a hit point on the terrain.
- What a mod could do: Ask the terrain for the color or scale at a point (for example to decide what plant or texture belongs at a spot), or the height and distance to ground from a position. A mod could read a biome color under a creature.
- Suggested Luau API: `local c = terrain.colorAt(pos); local h = terrain.heightAt(pos)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 5 exact, 2 equivalent. What a cube represents (planet surface cell, cube-map face) is not confirmed from this batch. Color units and ranges are not verified. No game testing. Review note: Name-only. Merged the transform height lookup finding (same function 00f71f90). Merged: Terrain height lookup applied to a transform.
- Data and ids: CCubeQuery fields: mpCtx, mpTerrain, mpViewer (+0x0c, +0x10, +0x14).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f70440 | 0x00f70450 | exact | src/game/SPTerrain/_at_00f70000.cpp:2782 |
| `(unnamed)` | 0x00f71220 | 0x00f71230 | equivalent | src/game/SPTerrain/_at_00f70000.cpp:2828 |
| `(unnamed)` | 0x00f715d0 | 0x00f715e0 | exact | src/game/SPTerrain/_at_00f70000.cpp:2870 |
| `(unnamed)` | 0x00f71610 | 0x00f71620 | exact | src/game/SPTerrain/_at_00f70000.cpp:2882 |
| `(unnamed)` | 0x00f716b0 | 0x00f716b0 | equivalent | src/game/SPTerrain/_at_00f70000.cpp:2908 |
| `(unnamed)` | 0x00f71f30 | 0x00f71ee0 | exact | src/game/SPTerrain/_at_00f70000.cpp:2955 |
| `(unnamed)` | 0x00f71f90 | 0x00f71f40 | exact | src/game/SPTerrain/_at_00f70000.cpp:2968 |

**Terrain-sphere table lookup by id**

- What the game does: TerrainMgr::Fn1 maps a terrain id in the range 0x1654c00..0x1654c06 to a value from a per-sphere table (3 entries per sphere, offset by the current terrain sphere index when flag is set). Id 0x1654c10 returns one value from a separate slot. Other ids return 0. Fn2 is a companion function that was not read in full.
- What a mod could do: Read per-terrain settings (for example water or height parameters) for the terrain sphere the player is on.
- Suggested Luau API: `planet.terrainValue(id)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact. Meaning of each id is unknown. Fn2 not read. Not tried in game.
- Data and ids: Ids 0x1654c00..0x1654c06 and 0x1654c10. Table offset 0x90 for the single slot.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b1daf0 | 0x00b1da30 | exact | src/game/SPGonzago/_at_00b1d870.cpp:51 |
| `(unnamed)` | 0x00b1de80 | 0x00b1ddc0 | exact | src/game/SPGonzago/_at_00b1d870.cpp:67 |

**Gradient, threshold and edge statistics on planet maps**

- What the game does: GatherGradientStats and ComputeThresholdFraction measure what fraction of a planet's height map is above a threshold, and in several height bands (below 3, mid, above 32). UpdateNormalMap and UpdateNormalMapRegion rebuild the normal map over a region, with slope and height ranges. BlendMapEdges blends map seams between cube faces.
- What a mod could do: Read how much of a planet is ocean, ice or mountain at a given level, to score a planet or drive a mission goal.
- Suggested Luau API: `game.planet.fractionAbove(level) / game.planet.stats()`
- Value / difficulty: medium / easy
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact, 3 equivalent. Read from source only. The band boundaries (3 and 32) are read from code and not named.
- Data and ids: Height map value offset 0x8000 per cell. Band thresholds in the function.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `GatherGradientStats` | 0x00f8afd0 | 0x00f8af70 | exact | src/game/SPTerrain/SPTerrainMap.cpp:1852 |
| `UpdateNormalMap` | 0x00f8b2b0 | 0x00f8b250 | equivalent | src/game/SPTerrain/SPTerrainMap.cpp:1888 |
| `(unnamed)` | 0x00f7d9d0 | 0x00f7d970 | equivalent | src/game/SPTerrain/SPTerrainMap.cpp:1603 |
| `cTerrainMap<unsigned int>::BlendMapEdges` | 0x00f8fe60 | 0x00f8fe00 | equivalent | src/game/SPTerrain/SPTerrainMap.cpp:2520 |

### Water, atmosphere, clouds and weather

The terrain code runs a weather manager and a state manager that read their settings from property lists. Some of it can be changed through the property data, some needs a hook.

**Water level, water rendering and atmosphere**

- What the game does: RefreshTerraform (dev name ResetWaterLevel) reads a planet water property (0x3a23f98), builds a height histogram, converts the water height to a ratio and passes it to the planet's water-level update. RenderWater and RenderAtmosphere draw the water and atmosphere passes. UpdateRotationalVariables updates spin-related values each tick.
- What a mod could do: Read or set the water height of a planet, or trigger a water level refresh after changing the terrain. A mod could raise or lower the sea level.
- Suggested Luau API: `game.planet.waterLevel() / game.planet.setWaterLevel(h)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 4 exact. Read from source only. The refresh path rebuilds a histogram, so it may be heavy if called often; not timed in game.
- Data and ids: Water height property 0x3a23f98 (vector, x is the height).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainSphere::ResetWaterLevel` | 0x00f9eda0 | 0x00f9ed60 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:7007 |
| `cTerrainSphere::RenderWater` | 0x00f98020 | 0x00f97fc0 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:4949 |
| `cTerrainSphere::RenderAtmosphere` | 0x00f981d0 | 0x00f98170 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:4988 |
| `cTerrainSphere::UpdateRotationalVariables` | 0x00f9ba40 | 0x00f9b9e0 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:6027 |

**Planet state: sun, light ranges, color ramp, scatter and temperature inputs**

- What the game does: TerrainStateMgr Initialize reads a large set of planet float and vector properties (scatter parameters, lighting, atmosphere). UpdateEffects pushes sun direction, time of day, light ranges and water height into the effects global parameters. SetPointA, SetPointB and SetColorRampPoints rebuild the planet color ramp. SetTemperature, Update and UpdateFromDefinition feed temperature, atmosphere score and water level from the planet's map set.
- What a mod could do: Change a planet's sun direction, time of day, night shadow or dusk and dawn colors, atmosphere density and scatter, or the color ramp that colors terrain by height, from a script. Read the current temperature and water level of a planet.
- Suggested Luau API: `game.planet.sun.set(dir); game.planet.timeOfDay; game.planet.temperature(); game.planet.setColorRamp(points, values)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact, 4 equivalent. Read from source only; not run. Several property IDs are not named in the source; their meanings are inferred from the field they fill. Thread context: the update runs on the game's terrain update path.
- Data and ids: Planet property IDs include 0x257035a, 0x2570386, 0x2570391, 0x257039b, 0x25703a4, 0x25703ad, 0x25703b9, 0x25703c1, 0x25703cc, 0x25703d6, 0x25703e1, 0x23227bd, 0x60ae1385, 0x1c387e7, 0x1c387f2. Effects flags set: 0x5, 0xd, 0xe, 0xf, 0x15. Planet type tuning property 0x3a23f98 is read in the sphere code.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainStateMgr::Initialize` | 0x00fbe7d0 | 0x00fbe7a0 | exact | src/game/SPTerrain/SPTerrainStateMgr.cpp:1358 |
| `cTerrainStateMgr::UpdateEffects` | 0x00fbdc60 | 0x00fbdc30 | equivalent | src/game/SPTerrain/SPTerrainStateMgr.cpp:1092 |
| `cTerrainStateMgr::UpdateFromDefinition` | 0x00fbc130 | 0x00fbc100 | exact | match/slices/s00fbc130/s00fbc130.cpp |
| `cTerrainStateMgr::SetTemperature` | 0x00fbcc20 | 0x00fbcbf0 | equivalent | - |
| `cTerrainStateMgr::Update` | 0x00fbf570 | 0x00fbf540 | equivalent | - |
| `(unnamed)` | 0x00fbd6e0 | 0x00fbd6b0 | equivalent | src/game/SPTerrain/SPTerrainStateMgr.cpp:965 |

**Planet cloud type setting**

- What the game does: SetCloudType picks the cloud type on the weather manager by calling one of two setter functions (SetCloudTypeA or SetCloudTypeB) with a value from a property.
- What a mod could do: Switch the cloud look of a planet from a script (for example, to a storm cloud type).
- Suggested Luau API: `game.planet.setCloudType(kind)`
- Value / difficulty: low / easy
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact. Read from source only. The meaning of each cloud type value is not named in the code read.
- Data and ids: Weather setter calls at 0x00fc2f10 and 0x00fc2f30 (SetCloudTypeA, SetCloudTypeB).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainSphere::SetCloudType` | 0x00f9a590 | 0x00f9a530 | exact | match/slices/s00f99680/s00f99680.cpp |

**Weather on and off**

- What the game does: cWeatherManager::SetWeatherOn turns the weather system on or off by calling a target object's state function with 0 (on) or 2 (off). It returns early if no target is set.
- What a mod could do: Turn weather off in a scene (for example for a space view or a cutscene) or on again, from a script.
- Suggested Luau API: `game.weather.setEnabled(bool); game.weather.maxStorms(n)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 1 exact. Only the on/off call is in the batch; the storm count field is only seen as an offset. No game testing. Review note: Read SetWeatherOn: calls target->v0c(0) for on or v0c(2) for off; matches. Note this is a call on an inner target, so the vtable slot meaning is inferred.
- Data and ids: State values 0 (on) and 2 (off) passed to the target. Max storm count stored at +0x19c.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00fc3f00 | 0x00fc3ec0 | exact | src/game/SPTerrain/_at_00fc3e30.cpp:221 |

**Weather system: storms, cloud and atmosphere effects tuned by properties**

- What the game does: cWeatherManager reads a set of ids and values from its property list in UpdateProperties: atmosphere effect ids (low, mid, high), loop-box effect ids (atmosphere, ground, ice, cold, hot, lava ambient), evaporation, freeze, cold/warm/hot storm ids, local storm ids, storm loop-box ids, rain darkness and ramp time, atmosphere temperature change, cloud trail decay, write-force decay, float weights, max number of storms, and cloud colors. UpdateMapsOnTick spawns storms at random points on the sphere, applies cloud-trail decay to the cloud map and blends the jet stream wind map. Update picks the weather phase from planet temperature, atmosphere score and water level, and starts or kills effects accordingly. A separate debug cheat command (string 'weather') exists at 00fc7950.
- What a mod could do: Read or change the number of storms, the storm and rain look, cloud colors, or the atmosphere and loop-box effects per planet. A mod could make a planet always stormy, or raise the number of storms. A mod could react when a storm forms (by hooking the storm list).
- Suggested Luau API: `game.planet.weather.maxStorms(n) / game.planet.weather.cloudColor(kind, rgb) / ribosome.on('planet.stormSpawned', fn)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 6 exact, 4 equivalent. Read from source only; not run in game. The storm spawn rule (random point on the sphere, capped at max storms) comes from reading UpdateMapsOnTick. Storm lifetime and removal are not traced in this batch. Review note: Read UpdateProperties: the effect-id and storm property ids match; the max-storm default and storm spawn rule were not read. Property list is re-read when its modcount changes. Merged the debug cheat finding. Value lowered: needs property-list edits. Merged: Weather debug cheat command.
- Data and ids: Property ids include 0x3965482 (max storms), 0x037936cb/cf/d3 (atmosphere effect ids), 0x039a7491 (loop box atmosphere), 0x03a0ed2a (evaporation), 0x03a0ed39 (freeze), 0x037d32f3 (cold storm), 0x03a9006c (warm storm), 0x03a9006f (hot storm), 0x055ab884 (cold local storm), 0x0653e806 (rain darkness), 0x0653e7f7 (rain ramp ms), 0x060321d8 to 0x060321ee (cloud colors). Default max storms 5. Weather on/level properties 0x588bf6d and 0x3ffad0a. Cheat string 'weather'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cWeatherManager::UpdateProperties` | 0x00fc31f0 | 0x00fc31b0 | exact | src/game/SPTerrain/SPWeatherManager.cpp:389 |
| `cWeatherManager::cWeatherManager` | 0x00fc6640 | 0x00fc6600 | exact | src/game/SPTerrain/SPWeatherManager.cpp:476 |
| `(unnamed)` | 0x00fc7b30 | 0x00fc7af0 | exact | src/game/SPTerrain/SPWeatherManager.cpp:775 |
| `(unnamed)` | 0x00fc7430 | 0x00fc73f0 | equivalent | src/game/SPTerrain/SPWeatherManager.cpp:637 |
| `(unnamed)` | 0x00fc7950 | 0x00fc7910 | exact | src/game/SPTerrain/SPWeatherManager.cpp:710 |
| `cWeatherManager::UpdateTerrainPhase` | 0x00fc3f30 | 0x00fc3ef0 | equivalent | - |
| `cWeatherManager::UpdateEffects` | 0x00fc5f80 | 0x00fc5f40 | equivalent | - |
| `cWeatherManager::Init` | 0x00fc5900 | 0x00fc58c0 | equivalent | - |
| `cJetStreamMap::Velocity` | 0x00fc4ae0 | 0x00fc4aa0 | exact | match/slices/s00fc3e30/s00fc3e30.cpp |
| `(unnamed)` | 0x00fc2f50 | 0x00fc2f10 | exact | src/game/SPTerrain/SPWeatherManager.cpp:282 |

**Jet stream wind map and cloud map queries**

- What the game does: cJetStreamMap::Velocity returns the wind velocity at a position from the jet stream map. SetValues and SetValuesPressure fill the map from the terrain map set using two keys. UpdateMapsOnTick blends the global wind and cloud maps each tick.
- What a mod could do: Read the wind velocity at a point on a planet, for a mod that moves things with the wind or shows wind.
- Suggested Luau API: `game.planet.windAt(pos)`
- Value / difficulty: medium / easy
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact. Read from source only. The SetValues line is listed in the source with the batch file, and its address check is from the function comment.
- Data and ids: Keys gKeyJetA, gKeyJetB, gKeyPresA, gKeyPresB, gKeyMapA, gKeyMapB (map keys 0x3589357, 0x379a0aa, 0x354a47b).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cJetStreamMap::Velocity` | 0x00fc4ae0 | 0x00fc4aa0 | exact | match/slices/s00fc3e30/s00fc3e30.cpp |
| `(unnamed)` | 0x00fc3000 | 0x00fc2fc0 | exact | src/game/SPTerrain/SPWeatherManager.cpp:325 |

**Per-terrain-sphere tuning property list**

- What the game does: cTuning_b708d0::Load picks the index of the current terrain sphere (default 1), resets a tuning list, and loads the property list for that index from a table of property ids with an instance id. It then reads several float values from fixed addresses.
- What a mod could do: Change tuning per planet or terrain type by editing its property list.
- Suggested Luau API: `ribosome.tuning.terrain(index)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact. The table contents and what the float fields control are not known from the code here, and the rest of the function was not read. Not tried in the game.
- Data and ids: g_TerrainPropIDs table; g_TuningList; float fields at 0x015a2e6a, 0x015a2e78, 0x015a2e80 (f04, f00, f08 in the code)

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b708d0 | 0x00b709d0 | exact | src/game/SPGonzago/_at_00b70000.cpp:2581 |

**Terrain manager selects terrain entries by index**

- What the game does: TerrainMgr::Select5c0 picks one of up to 16 entries (a ref-counted object from a global table) and stores the index. Select5c4 swaps a ref-counted object from another global table, releasing the old one. Both return early when the index is unchanged or out of range.
- What a mod could do: Switch the terrain's active set (for example a planet's surface style or a biome set) from a script, by index.
- Suggested Luau API: `terrain.selectSet(index)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact. What the two tables hold (which look like terrain material or map sets) is not named in this batch. Index meaning unknown. No game testing.
- Data and ids: Select5c0 index max 0x10 (16). Tables at globals g_16d6d30 and g_16d6d70 (not named).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00fbaf10 | 0x00fbaee0 | exact | src/game/SPTerrain/_at_00fba330.cpp:49 |
| `(unnamed)` | 0x00fbaf50 | 0x00fbaf20 | exact | src/game/SPTerrain/_at_00fba330.cpp:63 |

### Planet species, plants and fruit

How a planet gets its plants and animals, how plant models are described, and what the plant and fruit simulation does each tick. Choosing which creations a planet gets is already covered by `planets.populate`; the findings below add runtime changes and reads.

**Planet plant and animal species: add, replace, cap and density** (Ribosome already has this: choosing the species a new planet gets, as `planets.populate`; the runtime add and replace below is new)

- What the game does: Two code paths exist. The low-LOD sim class AddPlantSpecies (0x00c809d0) refuses a key already in the planet's species list, refuses keys the species manager does not know (GetSpeciesFromID), refuses when the list already has 9 or more entries, then appends the key (PushKeyBC), adds it to the species table and calls SetInfoFromProps. The planet record methods FUN_00c73270 and FUN_00c732c0 append a 3-word key straight to the plant vector (mPData->mVecBC) or the animal vector (mPData->mVecD0) with no checks. ReplaceAnimalSpecies swaps an animal key and updates the scan map. UpdateFlora, UpdateFauna, the density setters and SimPlantAt/SimAnimalAt placement were not read.
- What a mod could do: Add a plant or animal species to a planet at runtime (through the checked path up to 9, or the raw path with no cap), swap an animal species, query what a planet holds, change density or place life on cells.
- Suggested Luau API: `game.planet(id).addSpecies('plant', key) ; game.planet(id).replaceAnimal(oldKey, newKey)`
- Value / difficulty: high / easy
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 7 exact, 7 equivalent, 1 complete-not-exact. Read AddPlantSpecies (cap check is count >= 9) and the two raw appenders. Vector offsets mVecBC and mVecD0 come from the struct and are consistent with the bodies. Merged from two findings; planets.populate already covers choosing species, so the new parts are runtime add/replace and the 9 cap. Density units unconfirmed. Not tried in game. Review note: Merged the two overlapping findings; read the checked add path and raw appenders. The cap of 9 and the checks apply only to the low-LOD path. Merged: Planet species list, density and placement of plants and animals.
- Data and ids: Species keys are 3 x uint32 (EA ResourceMan::Key style). Plant list at mPData->mVecBC, animal list at mPData->mVecD0 (offsets in the planet record).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanet::AddPlantSpecies` | 0x00c73270 | 0x00c73410 | exact | src/game/SPGonzago/SPPlanet.cpp:9159 |
| `cPlanet::AddAnimalSpecies` | 0x00c732c0 | 0x00c73460 | exact | src/game/SPGonzago/SPPlanet.cpp:9177 |
| `cPlanet::ReplaceAnimalSpecies` | 0x00c74730 | 0x00c748d0 | equivalent | src/game/SPGonzago/SPPlanet.cpp:9617 |
| `cPlanet::GetRandomAnimalSpecies` | 0x00c70c10 | 0x00c70db0 | exact | match/slices/s00c709d0/s00c709d0.cpp |
| `cPlanet::GetRandomPlantSpecies` | 0x00c70c90 | 0x00c70e30 | exact | match/slices/s00c709d0/s00c709d0.cpp |
| `cPlanet::HasPlantSpecies` | 0x00c70d40 | 0x00c70ee0 | exact | match/slices/s00c709d0/s00c709d0.cpp |
| `cPlanet::PlantSpeciesToTypeIndex` | 0x00c70d70 | 0x00c70f10 | exact | match/slices/s00c70d70/s00c70d70.cpp |
| `cSimPlanetLowLOD::AddPlantSpecies` | 0x00c809d0 | 0x00c80b70 | exact | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1741 |
| `cSimPlanetLowLOD::UpdateFlora` | 0x00c80a80 | 0x00c80c20 | equivalent | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1768 |
| `cSimPlanetLowLOD::UpdateFauna` | 0x00c80ce0 | 0x00c80e80 | equivalent | - |
| `cSimPlanetLowLOD::SetPlantDensity` | 0x00c81890 | 0x00c81a30 | equivalent | - |
| `cSimPlanetLowLOD::SetAnimalDensity` | 0x00c821b0 | 0x00c82340 | complete-not-exact | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1937 |
| `cSimPlanetLowLOD::SetSimPlantAt` | 0x00c81ab0 | 0x00c81c50 | equivalent | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1773 |
| `cSimPlanetLowLOD::SeedCellPlants` | 0x00c81f40 | 0x00c820d0 | equivalent | src/game/SPGonzago/SPSimPlanetLowLOD.cpp:1881 |
| `cSimPlanetLowLOD::SetSimAnimalAt` | 0x00c82400 | 0x00c82590 | equivalent | - |

**Planet species slots by emblem type (red, blue, green), and writing a species slot**

- What the game does: Each planet record keeps species keys (12 bytes) in a list. fn_bbc870 returns the n-th key whose species profile EmblemType() equals a category code; the category hashes 0x6d60a1cc, 0x29c388a, 0x3a8be428 are used by the aggregate FUN_00bbcb90 (names red, blue, green inferred). fn_bbc950 and FUN_00bbca30 walk the profile list counting entries by profile field 0x608 (fn_bbc950 counts profiles where it is 0; bbca30 counts where it is above 0) and return the matching key, or a default key when none. FUN_00bbc540 writes a planet's cargo slot and refreshes its draw state.
- What a mod could do: List which species a planet holds per emblem category, or check whether a planet has a species in a given slot before allowing an action. Could feed a planet-info display in a mod.
- Suggested Luau API: `game.planet.speciesInSlot(planet, 'red', 1)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 3 exact, 2 equivalent. Read 00bbc870, 00bbc950, 00bbca30 and the start of 00bbcb90. The profile-field offset 0x608 is used consistently in the bodies but comes from the struct, so treat it as unverified for other versions. 00bbc540 not read. Category names inferred. Not tried in game. Review note: Read four functions: emblem match confirmed; the 0x608 test goes opposite ways in two functions (original said only 'set'), fixed. Merged the cargo slot write finding in. Merged: Writing a planet's cargo slot and refreshing its draw state.
- Data and ids: Emblem category hashes 0x6d60a1cc (red), 0x29c388a (blue), 0x3a8be428 (green). Species list entries are 12 bytes (three 32-bit words). Profile field 0x608.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00bbc870 | 0x00bbc9e0 | exact | src/game/SPGonzago/SPUISpace.cpp:6229 |
| `(unnamed)` | 0x00bbca30 | 0x00bbcba0 | exact | src/game/SPGonzago/SPUISpace.cpp:6309 |
| `(unnamed)` | 0x00bbc950 | 0x00bbcac0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:6270 |
| `(unnamed)` | 0x00bbcb90 | 0x00bbcd00 | exact | src/game/SPGonzago/SPUISpace.cpp:6334 |
| `cSPUISpace::UpdateCargoSlots` | 0x00bbc540 | 0x00bbc6b0 | equivalent | src/game/SPGonzago/SPUISpace.cpp:6170 |

**Scanned-species state per planet**

- What the game does: Each planet keeps a scan map keyed by species. SetSpeciesAsScanned marks one species scanned, SetAllSpeciesAsScanned marks the whole list, and IsSpeciesScanned reads the flag. The map lives in the current terrain sphere's scanned table.
- What a mod could do: Unlock or reset scan entries for a planet, check whether a creature was already scanned, or trigger a reward when the last species is scanned.
- Suggested Luau API: `game.planet(id).isScanned(key) ; game.planet(id).setScanned(key, true)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 2 exact, 1 equivalent. The lifted SetSpeciesAsScanned body only does a find and returns the flag; it does not visibly write one, so the name may be wrong or the lift incomplete. Exact map layout inferred. Review note: Read SetSpeciesAsScanned/IsSpeciesScanned: they look up the planet's comm context in the terrain sphere's scanned table and read mMaps[0] / mMaps[1]; note Set is just a lookup returning a flag in this lifted code, not obviously a writer.
- Data and ids: Scan map per planet in the terrain sphere (scanned table keyed by comm context); entries carry an mbScanned byte.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanet::SetSpeciesAsScanned` | 0x00c73ea0 | 0x00c74040 | exact | src/game/SPGonzago/SPPlanet.cpp:9479 |
| `cPlanet::IsSpeciesScanned` | 0x00c73f10 | 0x00c740b0 | exact | src/game/SPGonzago/SPPlanet.cpp:9495 |
| `cPlanet::SetAllSpeciesAsScanned` | 0x00c73cf0 | 0x00c73e90 | equivalent | src/game/SPGonzago/SPPlanet.cpp:9443 |

**Plant species cargo info built from a species profile and cached**

- What the game does: S::FUN_00b900a0 reads a species profile (a key at +0x504 and a property at +0x50c), fills a cargo info record with property values (ids 0xf9efbb to 0xf9efbe and 0x279a9c8, and three float properties 0x4057881, 0x254cf89, 0x254cf8f, 0x254cf97), and stores it in a cache keyed by a derived id. FUN_00b90410 looks up that cache and builds the entry from the species manager if missing.
- What a mod could do: Read plant cargo values for a species, or change them through the species properties before planet generation.
- Suggested Luau API: `game.species(id).cargo`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 equivalent, 2 exact. Property meanings are not named in the code.
- Data and ids: Property ids 0xf9efbb, 0xf9efbc, 0xf9efbd, 0xf9efbe, 0x279a9c8, 0x4057881, 0x254cf89, 0x254cf8f, 0x254cf97; cargo info size 0xa4; default type handles 0x01465798, 0x01465790, 0x0146576c

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b900a0 | 0x00b901f0 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:2189 |
| `(unnamed)` | 0x00b90410 | 0x00b90560 | exact | src/game/SPGonzago/_at_00b90000.cpp:2279 |
| `(unnamed)` | 0x00b90010 | 0x00b90160 | exact | src/game/SPGonzago/_at_00b90000.cpp:2167 |

**Plant model attribute table**

- What the game does: InitModelAttributes fills a table of attributes for plant models: four LOD model IDs (mModelIDLOD0 to LOD3), an alpha model, and base, canopy and height radii. Each attribute has a property ID, an offset (0x7c to 0x9c), read and write functions, text functions, a validator, and a default setter for the radii and alpha model.
- What a mod could do: Change plant model IDs or sizes through tuning or property data. Add new plant model fields.
- Suggested Luau API: `tuning.set('plant.height', v) (per species)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 5 exact. Setter file line numbers are the declarations in the file. Not tried in the game.
- Data and ids: Property IDs: mModelIDLOD0 0x384448b, LOD1 0x384448c, LOD2 0x384448f, LOD3 0x3844491, mAlphaModel 0x5ada0bb, mBaseRadius 0x5ad9efa, mCanopyRadius 0x5ad9f00, mHeight 0x5ad9f03. Offsets 0x7c, 0x80, 0x84, 0x88, 0x8c, 0x94, 0x98, 0x9c.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `$E409` | 0x01324260 | 0x01324260 | exact | src/game/SPGonzago/SPPlantSpeciesManager.cpp:257 |
| `(unnamed)` | 0x00b8f8b0 | 0x00b8fa00 | exact | src/game/SPGonzago/MoreSmallFunctions.cpp:1489 |
| `(unnamed)` | 0x00b8f8d0 | 0x00b8fa20 | exact | match/synth/fnptr_field_call_store_float_global.cpp |
| `(unnamed)` | 0x00b8f8f0 | 0x00b8fa40 | exact | match/synth/fnptr_field_call_store_float_global.cpp |
| `(unnamed)` | 0x00b8f910 | 0x00b8fa60 | exact | match/synth/fnptr_field_call_store_float_global.cpp |

**Plant effect scale**

- What the game does: UpdateEffectScale reads a plant's effect scale and writes it to the plant's animated model. When the scale is not 1.0 it sets the target's value to zero and flags an update; when it is 1.0 it sets the value to one. HandleSimulationUpdate runs this per tick.
- What a mod could do: Make a plant's visual effect bigger or smaller, based on game data.
- Suggested Luau API: `ribosome.plants.onUpdate(fn)`
- Value / difficulty: low / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact, 1 equivalent. The 0.0 versus 1.0 branch is inverted from a naive read; check in game before relying on it.
- Data and ids: Effect value at +0x58 of the target; update flag bit 2 at +0x4

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00e8d1e0 | 0x00e8d1c0 | exact | src/game/SPGonzago/SPGamePlantView.cpp:184 |
| `cGamePlantView::HandleSimulationUpdate` | 0x00e8d260 | 0x00e8d240 | equivalent | src/game/SPGonzago/SPGamePlantView.cpp:204 |

**Tree fruit simulation**

- What the game does: Fruit objects have Initialize, Reset, AddTime, GetObstacleValue and a Write method for saves. GetFruitHeight returns height from a grid value scaled by 0.25. GetFruitPosition gives the fruit position. A keyed value lookup returns three fields by key (0x29c388a, 0x3a8be428, 0x6d60a1cc).
- What a mod could do: Read fruit height or position, or change how fruit ripens by hooking AddTime.
- Suggested Luau API: `ribosome.hook('fruit.addTime', fn)`
- Value / difficulty: low / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 5 exact, 1 equivalent. Role of the keyed fields is not confirmed. Not tried in the game.
- Data and ids: Keyed values 0x29c388a, 0x3a8be428, 0x6d60a1cc.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTreeData::GetFruitHeight` | 0x00aff240 | 0x00aff1c0 | exact | src/game/SPGonzago/SPPlanet.cpp:3952 |
| `cTreeData::GetFruitPosition` | 0x00b02b90 | 0x00b02af0 | equivalent | src/game/SPGonzago/SPPlanet.cpp:5445 |
| `(unnamed)` | 0x00aff280 | 0x00aff200 | exact | src/game/SPGonzago/SPPlanet.cpp:3972 |
| `(unnamed)` | 0x00aff700 | 0x00aff680 | exact | src/game/SPGonzago/SPPlanet.cpp:4068 |
| `(unnamed)` | 0x00aff550 | 0x00aff4d0 | exact | src/game/SPGonzago/SPPlanet.cpp:4043 |
| `(unnamed)` | 0x00aff250 | 0x00aff1d0 | exact | src/game/SPGonzago/SPPlanet.cpp:3958 |

**Spawner creates plants and other objects from a species**

- What the game does: Spawner::Spawn takes a request with an element list, a model reference, and ids. For hashes 0x25630b7, 0x477c00d and 0x2e9977e (plant kinds) it finds the plant entry, then its species, and takes the default position, kind, size and value from the species. Hash 0x31018b9 is another kind. Ids 0 and 0x2ebcd6a6 are skipped. It then creates the object with those sizes and a key from the kind and an extra value.
- What a mod could do: Spawn a plant or object at a chosen point with a species' size and value, for scripted worlds or events.
- Suggested Luau API: `ribosome.spawn.plant(speciesId, x, y, z) and ribosome.on('spawn.created', fn)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 equivalent. Only the start of the function was read in full. Not all kinds are named. Not tried in the game.
- Data and ids: hashes 0x25630b7, 0x477c00d, 0x2e9977e, 0x31018b9; skip ids 0 and 0x2ebcd6a6; species kind values such as 0x29c388a (kind 1); plant manager and species manager lookups

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b76f10 | 0x00b77060 | equivalent | src/game/SPGonzago/_at_00b70000.cpp:5208 |

**Terrain distribution info copy**

- What the game does: cTerrainDistributeInfo::cTypeInfo copy operator copies one distribution record (what plants or objects are spread on a terrain type).
- What a mod could do: None directly; the record it copies is the data a mod would edit in the terrain's distribution tables.
- Suggested Luau API: none suggested in the findings.
- Value / difficulty: low / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact. Copy only; the distribution logic is elsewhere.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainDistributeInfo::cTypeInfo::operator=` | 0x00b2b150 | 0x00b2b290 | exact | src/game/SPGonzago/SPGamePlantManager.cpp:67 |

### Planet generation, definitions and tuning

What happens when a planet is built: the definition, the tuning programs and property lists, the spawn tables and the spot grid. Most of it runs once at generation time, so a mod has to act before that point or replace data files.

**Planet definition creation, picking and database save and load**

- What the game does: CreatePlanetFromDefinition builds a planet sphere from a planet property list. PickPlanetProps seeds the effect random generator and picks one random entry from each of ten key arrays (property ids 0x40cf84e to 0x40cf857) into a planet definition. CreatePlanetDefinitionFromScript loads a definition from a property manager key. LoadPlanetDefinitions and SavePlanetDefinitions read and write a planet definition database; saving writes a temp file and then a lastSave file in the save area.
- What a mod could do: Create a planet from a script definition, reroll planet traits from a seed, or read and write the planet definition database. A mod could list or change which species or effects a planet gets, if those come through these key arrays.
- Suggested Luau API: `game.planets.create(definitionName, seed) / game.planets.pickTraits(seed) / ribosome.on('planet.created', fn)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 7 equivalent. Read from source only; not tried in game. The SPTerrainResourceManager nonmatching notes say LoadPlanetDefinitions equivalence is weak (31 percent coverage), so loader behaviour is less certain. Which key arrays hold species is not named in the source. Review note: Name-only; lowered value, fixed 'ribbon' to 'ribosome' in the sketch. Loader marked weakly matched by the finding itself.
- Data and ids: Random pick key property IDs 0x40cf84e to 0x40cf857 (ten arrays). Planet creation property 0x2a907b7 (uint32 type check). Files: '%ls%ls.pld' and '%lstemp.pld' and 'lastSave.pld'. Save area id 0x4729a47. Allocator tags 'Terrain/ResourceManager/...'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainResourceManager::CreatePlanetFromDefinition` | 0x00f932f0 | 0x00f93290 | equivalent | src/game/SPTerrain/SPTerrainResourceManager.cpp:190 |
| `cTerrainResourceManager::ApplyScriptSets` | 0x00f93dd0 | 0x00f93d70 | equivalent | src/game/SPTerrain/SPTerrainResourceManager.cpp:530 |
| `cTerrainResourceManager::CreatePlanetDefinitionFromScript` | 0x00f94480 | 0x00f94420 | equivalent | src/game/SPTerrain/SPTerrainResourceManager.cpp:693 |
| `cTerrainResourceManager::LoadPlanetDefinitions` | 0x00f93c40 | 0x00f93be0 | equivalent | src/game/SPTerrain/SPTerrainResourceManager.cpp:478 |
| `cTerrainResourceManager::SavePlanetDefinitions` | 0x00f94820 | 0x00f947c0 | equivalent | src/game/SPTerrain/SPTerrainResourceManager.cpp:797 |
| `cTerrainResourceManager::ResetPlanetDefinition` | 0x00f93790 | 0x00f93730 | equivalent | src/game/SPTerrain/SPTerrainResourceManager.cpp:317 |
| `cTerrainResourceManager::GetPlanetInfo` | 0x00f931f0 | 0x00f93190 | equivalent | src/game/SPTerrain/SPTerrainResourceManager.cpp:154 |

**Planet sphere creation, definition and shutdown**

- What the game does: CreateTerrainSphere and CreateTerrainSystem are factory functions. cTerrainSphere::Initialize creates the decal manager, viewer, state manager, weather manager, quad pool and impostor job, and reads app properties. GenerateFromDefinition and SetDefinition build the planet from a definition. Shutdown and the state manager Shutdown tear down effects and render resources.
- What a mod could do: Hook planet creation to tweak a planet as it is built, or react to a planet being generated or torn down. Get the active planet sphere object for a script.
- Suggested Luau API: `ribosome.on('planet.generated', fn) / game.planet.active() / game.planet.regenerate()`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 3 exact, 4 equivalent. Read from source only. The TSV dev name GetConfig is attached to the Initialize body, so the names disagree; the address is the one that matters. Hooks on these would need care around threading and the deferred update jobs. Review note: Name-only; fixed 'ribbon' to 'ribosome' in the sketch.
- Data and ids: Sphere property IDs read at init: 0xe8172372 (int), 0x54046ee, 0x144ca94f, 0x54046fa (float). Allocator tags 'Terrain/Sphere/...'. Global init count g_TerrainInitCount.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `CreateTerrainSphere` | 0x00fa23a0 | 0x00fa2350 | exact | src/game/SPTerrain/MoreSmallFunctions.cpp:30 |
| `CreateTerrainSystem` | 0x00fc1e10 | 0x00fc1dd0 | exact | src/game/SPTerrain/MoreSmallFunctions.cpp:40 |
| `cTerrainSphere::GetConfig` | 0x00fa0f90 | 0x00fa0f40 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:7404 |
| `cTerrainSphere::GenerateFromDefinition` | 0x00f9b8c0 | 0x00f9b860 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:5984 |
| `cTerrainSphere::SetDefinition` | 0x00fa9d20 | 0x00fa9cd0 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:10255 |
| `cTerrainSphere::Shutdown` | 0x00fa48d0 | 0x00fa4880 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:8456 |
| `cTerrainStateMgr::Shutdown` | 0x00fbe4f0 | 0x00fbe4c0 | equivalent | src/game/SPTerrain/SPTerrainStateMgr.cpp:1292 |

**Terrain sphere message handler and terrain messages posted**

- What the game does: cTerrainSphere::HandleMessage reacts to message ids 0x44edd9c (sets state to 1), 0x3d5bf9a (runs the impostor update when an editor mode is active), 0x44edd9a (sets state to -1) and 0x87d5f9bf (runs the background map completion path). The completion path pins models to the terrain, posts message 0x182c582 with face vector and size data, and runs the face sub-steps. Geometry changes are sent as kMessageTerrainGeometryChange messages, and end-of-background-map generation as kMessageEndBackgroundMapGeneration.
- What a mod could do: Listen to the message that says the terrain geometry changed, or that a planet's background map finished generating, to refresh a mod's own state (for example to re-place objects on the new ground).
- Suggested Luau API: `ribosome.on('terrain.geometryChanged', fn) / ribosome.on('terrain.backgroundMapDone', fn)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 2 equivalent, 1 partial. Read HandleMessage: ids 0x44edd9c (state 1), 0x3d5bf9a (impostor update when the terrain editor is in mode A or B), 0x44edd9a (state -1) and 0x87d5f9bf (background map completion, checked against g_TerrainInitCount and this) confirmed. The completion path was only partly read. Message 0x182c582 is posted here with face/size data and is also handled by the noun manager with a position and radius, so the payload layout is not settled. Payload layouts beyond the id are inferred. Review note: Read HandleMessage: message ids and conditions confirmed. Lowered value; fixed 'ribbon' to 'ribosome'.
- Data and ids: Message ids: 0x44edd9c, 0x3d5bf9a, 0x44edd9a, 0x87d5f9bf, posted 0x182c582. Names: 'Terrain/Sphere/kMessageTerrainGeometryChange', 'Terrain/Sphere/kMessageEndBackgroundMapGeneration'. Pins to terrain are posted through MessageServer Post4.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainSphere::HandleMessage` | 0x00fa9300 | 0x00fa92b0 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:10011 |
| `cTerrainSphere::GenerateImpostorFace` | 0x00fa0560 | 0x00fa0520 | partial | src/game/SPTerrain/SPTerrainSphere.cpp:7220 |
| `cTerrainMapJobInfo::DoControlMapUpdate` | 0x00fa9790 | 0x00fa9740 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:10139 |

**Tribe, city, colony and vehicle counts come from Arithmetica tuning programs**

- What the game does: Planet setup loads Arithmetica tuning programs by hashed id and reads named variables: water_fraction, population_min/max and wealth_min/max (FUN_00b969e0); num_tribes, tribe_pop and tribe_food (00b96aa0); num_cities plus a wealth range (00b96b80); num_cities_in_colony or num_cities_in_home_planet (00b96d40, chosen by a planet test); num_harvesters and num_offensive_vehicles (00b96fa0). These create tribe, civ, city and vehicle data objects. 00b96f40 dispatches on the planet type (cases 2, 4, 5) to the tribe, city and colony generators.
- What a mod could do: Change how many tribes, cities or vehicles a generated planet starts with, or how big the starting populations and wealth are, by overriding the named variables before the generator runs. Make a planet-type-specific rule by hooking the dispatcher.
- Suggested Luau API: `game.tuning.get('num_tribes') / game.tuning.set('num_cities', n) read and override the generation program; ribosome.on('planet.generate', fn) with the planet type`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 2 exact, 4 equivalent. Verified three of the six functions by reading. Overrides in practice mean shipping replacement Arithmetica files (ids 0x18657795, 0xa1ed6e3c, 0x9dd95c4, group 0x24a4f5a); a runtime game.tuning API would need hooking the variable lookup. The rest is as before: meanings inferred from names, files not read. Review note: Read 00b969e0, 00b96aa0, 00b96b80: they load Arithmetica files by id and read the named variables as stated (00b969e0 also sets water_fraction as an input and stores population/wealth into globals). Overriding means replacing the Arithmetica files in a mod, not a runtime Luau call; value lowered.
- Data and ids: Variables: water_fraction, population_min, population_max, wealth_min, wealth_max, num_tribes, tribe_pop, tribe_food, num_cities, num_cities_in_colony, num_cities_in_home_planet, num_harvesters, num_offensive_vehicles. Arithmetica file ids 0x18657795, 0xa1ed6e3c, 0x9dd95c4 (group 0x24a4f5a). Planet-type ids 0x1654c01 to 0x1654c05.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b969e0 | 0x00b96b30 | exact | src/game/SPGonzago/_at_00b90000.cpp:4019 |
| `(unnamed)` | 0x00b96aa0 | 0x00b96bf0 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4036 |
| `(unnamed)` | 0x00b96b80 | 0x00b96cd0 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4061 |
| `(unnamed)` | 0x00b96d40 | 0x00b96e90 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4104 |
| `(unnamed)` | 0x00b96f40 | 0x00b97090 | exact | src/game/SPGonzago/_at_00b90000.cpp:4183 |
| `(unnamed)` | 0x00b96fa0 | 0x00b970f0 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4202 |

**Planet terraform and water tuning read from the property list**

- What the game does: UpdateTerrainTerraformTuning reads a set of float properties from one property-list instance (instance 0xa6d1bc70, group 0x2ae0c7e) and copies them into globals: lava threshold and max coverage, terraform radii T1 to T3, min-water perfect score, radius, ice thresholds, vacuum, atmosphere and heat thresholds, max water and max water threshold 2. Each is used by the terraform score and water-level functions.
- What a mod could do: A mod could change these tuning values at runtime to make planets easier or harder to terraform, to move the lava or ice thresholds, or to shift how much water a planet holds, without editing game files. A reader could show the current values in a debug panel.
- Suggested Luau API: `game.planet.tuning.set('lavaThreshold', 0.85) / game.planet.tuning.get(...)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 1 equivalent. Read from source only; not run or tried in the game. The source reads property 0x32a54be twice (once with no type check), which looks like a copy slip. Values are globals, so changes apply to all planets once the function runs again. Review note: Read UpdateTerrainTerraformTuning: instance 0xa6d1bc70, group 0x2ae0c7e, float properties type 0xd copied into globals (g_kLavaThreshold etc.); property 0x32a54be is read twice. Confirmed.
- Data and ids: Property list instance 0xa6d1bc70 group 0x2ae0c7e; property IDs 0x32a52a3, 0x32a52a9, 0x32a54be, 0x32a5609, 0x32a560a, 0x32a4b09, 0x32a4b27, 0x333abe8, 0x333af28, 0x333ade9, 0x333b2c0, 0x333b6e5, 0x3349823, 0x334982b, 0x32a4b46, 0x32a4b62. Only float-typed properties (type 0xd) are applied.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `UpdateTerrainTerraformTuning` | 0x00fc23b0 | 0x00fc2370 | equivalent | src/game/SPTerrain/SPTerrainTerraform.cpp:184 |

**Planet tuning values read from a property list**

- What the game does: LoadPlanetTuning reads thirteen hashed property values (three bools and ten floats) from a property list into global planet tuning. CapsuleShape::LoadSphereTuning calls it, then reads its own thirteen values (one int with default 10 and twelve floats) into collision tuning globals.
- What a mod could do: Change the planet and collision tuning by editing the property list, without code changes. The values control the planet's physics feel.
- Suggested Luau API: `ribosome.tuning.get('planet.<name>') once the hashed ids are named`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact. Property names are hashed, so the meaning of each id is not known yet. Values are read at load time, so a mod would reload the list to see changes. Not tried in the game.
- Data and ids: property ids (hashed) 0xdaeb0c3, 0x48ae581d, 0x35a44d51, 0x45d6c96b, 0x68e23f96, 0x99d89285, 0x85f3d491, 0x7161041a, 0xd339bde9, 0x9a1e6eb8, 0xd55b5929, 0x14750a09, 0x3ac2d33a; collision ids 0x21859677, 0xc03f2383, 0xa098ae0a, 0xfb8c381c, 0x96b2b086, 0x182b28da, 0x45b2dc22, 0x85a22616, 0xb06ebb0e, 0x1cd0a1f, 0xd087a9d6, 0xaf48a431, 0x617d0eea

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b51460 | 0x00b51530 | exact | src/game/SPGonzago/_at_00b50000.cpp:2293 |
| `(unnamed)` | 0x00b41390 | 0x00b41490 | exact | src/game/SPGonzago/_at_00b40000.cpp:3011 |

**Spawn table loaded from a stream with per-entry keep flags**

- What the game does: FUN_00b98c00 reads a count and then entries (two keys, a key record, a keep flag) from a stream source and inserts those with a known species profile into the global spawn table, sorted by key. cSpawnTable::Insert (00b98230) and AllocNode (00b98270) do the insertion.
- What a mod could do: Read or rewrite which spawn entries a planet uses, if the table can be inspected after load.
- Suggested Luau API: `game.spawns.list() (read-only first)`
- Value / difficulty: low / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 equivalent, 1 exact. Stream layout partly inferred from reads. Keep-flag meaning unknown.
- Data and ids: Stream fields: count, key0, key1, key record, keep flag; global g_SpawnTable

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b98c00 | 0x00b98d50 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4531 |
| `(unnamed)` | 0x00b98230 | 0x00b98380 | exact | src/game/SPGonzago/_at_00b90000.cpp:4311 |

**Spawn definitions placed on the planet by property lists, with offsets**

- What the game does: FUN_00b9c830 walks the planet's world entries within a distance of a position, keeps those on the same continent, and places spawn definitions from a property list (spawn and archetype ids). FUN_00b9d640 places one definition and records placed entries in its placed set so the same one is not placed twice. FUN_00b9d6d0 applies position offsets from properties 0x24a02634, 0xcbb8d102 and 0x561c98ac and an item list from 0xbb64b481 before placing.
- What a mod could do: Add or move objects on generated planets by editing the property lists that drive these spawns, or hook the placement to add a custom spawn.
- Suggested Luau API: `game.planet.spawn(defId, pos) ; ribosome.on('planet.spawnPlaced', fn)`
- Value / difficulty: medium / hard
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 2 equivalent, 1 exact. Only FUN_00b9d6d0 was read closely: it reads three float offsets (0x24a02634, 0xcbb8d102, 0x561c98ac) and an item list 0xbb64b481 and passes them to FUN_00b90ea0 and FUN_00b9aa10. FUN_00b9d640 looks decompile-damaged (it tests that the key IS in the placed set before placing), so the 'not placed twice' claim is doubtful. Property id to spawn-kind mapping is unnamed. Placement is at generation time. Review note: Read 00b9d640 and 00b9d6d0. Offsets and item list confirmed; the placed-set logic reads inverted so that claim is shaky. Lowered value to medium.
- Data and ids: Property ids 0x24a02634, 0xcbb8d102, 0x561c98ac (offsets), 0xbb64b481 (items), spawn property list ids passed in by caller

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b9c830 | 0x00b9c980 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:5074 |
| `(unnamed)` | 0x00b9d640 | 0x00b9d790 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:5263 |
| `(unnamed)` | 0x00b9d6d0 | 0x00b9d820 | exact | src/game/SPGonzago/_at_00b90000.cpp:5283 |

**Placement spots and rings per planet type (spot grid)**

- What the game does: SetupPlanetSpots (00ba0770) builds a list of spots from planet objects that have radius properties (0x254cf89 or 0x4ee9f45) and an optional clustered flag (0x3f6d22a). Spacing and ring distances (ringA0-2, ringB0-2) and minRadius come from a tuning property list (0x302a1c9) keyed by planet type 0x1654c01 to 0x1654c05 and the terrain sphere type. Then it fills a spot grid per face and can fill regions, so later placement avoids occupied areas.
- What a mod could do: Change exclusion radii and spacing around planet objects, or add spots, to control where things can be placed on a generated planet.
- Suggested Luau API: `game.planet.spots() read; game.tuning.set('spot.spacing', 40) per planet type`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact, 1 equivalent. Ring meanings are inferred from the code, not confirmed. Spot grid is rebuilt on stage setup, so overrides must be applied before that.
- Data and ids: Property ids 0x254cf89, 0x4ee9f45, 0x3f6d22a, tuning list 0x302a1c9, ring keys 0xb0111ed1, 0x87ddd867, 0x2f508b9, 0xa63177bd, 0xea319a1b, 0x15d94435, min radius 0x231eb8cd, spacing 0xfbc81b2, sphere ring flag 0x4cfe50d0; planet types 0x1654c01 to 0x1654c05

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00ba0770 | 0x00ba08c0 | exact | src/game/SPGonzago/_at_00ba0000.cpp:1813 |
| `(unnamed)` | 0x00b983b0 | 0x00b98500 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4385 |

**Planet collision body is created and rebuilt when the planet changes**

- What the game does: CreatePlanetBody builds a Havok rigid body for the planet model (unit scale, motion type 7, a filter value) and adds it to the Havok world. PlanetWatcher::Update, once per step, checks that the body still points at the current planet model and map owner, and rebuilds it (FUN_00b4f7f0 then CreatePlanetBody) when either changes.
- What a mod could do: Change the planet's collision (for example a different filter or shape) after load, or read the planet body's existence.
- Suggested Luau API: `ribosome.on('planet.bodyRebuilt', fn)`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 equivalent, 1 exact. The Havok API names are placeholders. Changing the body in a live game may crash if the rebuild path is skipped. Not tried in the game.
- Data and ids: motion type 7; filter 1; body and planet globals; planet body property 0 and 1

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b512f0 | 0x00b513c0 | equivalent | src/game/SPGonzago/_at_00b50000.cpp:2266 |
| `(unnamed)` | 0x00b515e0 | 0x00b516b0 | exact | src/game/SPGonzago/_at_00b50000.cpp:2311 |

**Per-frame planet watcher and Havok update**

- What the game does: C101::M_d7a0 calls the planet watcher's Update and the Havok system's per-frame function (FUN_00b5a2d0), then sets a global flag g_167ece0 to 1. It is a frame driver for planet physics.
- What a mod could do: Hook a per-frame point for planet logic (for example to run mod code once per simulation step).
- Suggested Luau API: `ribosome.on('planet.update', fn)`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact. Only one call site was read; the flag's meaning is unknown. Not tried in game.
- Data and ids: Global g_167ece0.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b3d7a0 | 0x00b3d8a0 | exact | src/game/SPGonzago/_at_00b30000.cpp:2375 |

**Per-game-mode float selector (creature, tribe, civ, space)**

- What the game does: C101::M_cf00 returns one float chosen by the current game mode: f14 in creature mode, f1c in tribe mode, f24 in civ mode, f2c in space mode, and 1000.0 otherwise. ModeValue and ModeValueAlt (in a match slice) appear to do the same kind of per-mode lookup.
- What a mod could do: Read a per-mode limit (likely a range or detail distance, meaning unconfirmed) and change it per game mode.
- Suggested Luau API: `tuning.perMode('range') ; tuning.set('creature', value)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 3 exact. What the four values control is not confirmed. The owner class C101 is a placeholder name. Not tried in game.
- Data and ids: Fields f14, f1c, f24, f2c of the owner object; default 1000.0.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b3cf00 | 0x00b3d000 | exact | src/game/SPGonzago/_at_00b30000.cpp:2291 |
| `(unnamed)` | 0x00b3ce80 | 0x00b3cf80 | exact | match/slices/s00b3bef0/s00b3bef0.cpp |
| `(unnamed)` | 0x00b3cec0 | 0x00b3cfc0 | exact | match/slices/s00b3bef0/s00b3bef0.cpp |

**Activate the planet simulation**

- What the game does: FUN_00c71e70 (the planet's sim activation) creates a planet sim noun the first time it is needed, from a fixed type key, then links the planet into it and runs two setup calls.
- What a mod could do: Hook when a planet's simulation first comes alive, to set it up.
- Suggested Luau API: `ribosome.on('planet.simActivated', fn)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact. Sets up through a noun manager; ordering with respect to scene load is not checked. Not tried in the game.
- Data and ids: Noun type key 0x3572e72.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanet::PlanetSimActivate` | 0x00c71e70 | 0x00c72010 | exact | match/slices/s00c71bf0/s00c71bf0.cpp |

### Terrain editing, brushes, decals and distribution

The terrain editor, its brush scripts, the decal and lighting-region system, the distribution grid that scatters effects over the ground, and what models do to the ground under them.

**Player terrain modifications stored and cleared**

- What the game does: AddPlayerModification takes a modification from the effects manager (looked up through a fixed id on the effects manager) and stores it on the sphere, marking it to relevel the terrain. ClearPlayerModifications removes all stored player modifications for the relevel group and updates the description. Relevel and ApplyLevel then apply the planet's leveling.
- What a mod could do: Count or clear the player's terrain changes on a planet, or apply a custom leveling. A mod could reset a planet after a player has reshaped it, or reward reshaping.
- Suggested Luau API: `game.planet.playerEdits.count() / game.planet.playerEdits.clear()`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact, 2 equivalent. Read from source only. The semantics of relevel groups beyond clearing are partly inferred.
- Data and ids: Effects manager lookup id 0x3fbae24 (the model manager id is shared). Relevel record size 0xac bytes. Relevel groups in mRelevels[2].

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainSphere::AddPlayerModification` | 0x00fa7220 | 0x00fa71d0 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:9497 |
| `cTerrainSphere::ClearPlayerModifications` | 0x00fa73c0 | 0x00fa7370 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:9551 |
| `cTerrainSphere::Relevel` | 0x00fa43e0 | 0x00fa4390 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:8296 |
| `cTerrainSphere::ApplyLevel` | 0x00f9d5c0 | 0x00f9d570 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:6508 |

**Models flatten, paint or mark terrain through footprints**

- What the game does: Models placed on a planet can leave a footprint on the terrain. ApplyModelFootprint reads footprint parameters from the model's properties (a vector with width and angle, and a flag to skip for special mode) and draws it as a decal or a height change in each face box. ModelFootprint and AddPaintDecalsFromModels collect the models' footprints, and RequestPaintDecalsFromModels asks for paint decals. ClearModels and RemoveModelsAndEffects clear the list of models and their effects. SetModels reads the model key array from the definition.
- What a mod could do: Give a creature or building a footprint that flattens or paints the ground under it, read which models sit on the terrain, or clear and reset them. A mod could add ground marks under a custom object.
- Suggested Luau API: `game.model.setTerrainFootprint(obj, width, angle) / game.planet.models() / game.planet.clearModels()`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 6 equivalent, 5 exact. Read from source only; not tried in game. The footprint geometry (how height and paint are split across the face boxes) is only partly read. Review note: Name-only; lowered value, footprint geometry unread.
- Data and ids: Footprint property 0x3b28c1d (vector: width, angle). Model key array property 0x3a90c57. Special mode check against gSpecialMode.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainSphere::ApplyModelFootprint` | 0x00fa3c10 | 0x00fa3bc0 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:8140 |
| `cTerrainSphere::AddModelFootprint` | 0x00fa6c60 | 0x00fa6c10 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:9325 |
| `cTerrainSphere::RequestModelFootprint` | 0x00fa5ee0 | 0x00fa5e90 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:9036 |
| `cTerrainSphere::RequestPaintDecalsFromModels` | 0x00fa86c0 | 0x00fa8670 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:9904 |
| `cTerrainSphere::AddPaintDecalsFromModels` | 0x00fa6130 | 0x00fa60e0 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:9073 |
| `cTerrainSphere::SetModels` | 0x00fa96d0 | 0x00fa9680 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:10112 |
| `cTerrainSphere::ClearModels` | 0x00fa5e40 | 0x00fa5df0 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:9012 |
| `cTerrainSphere::RemoveModelsAndEffects` | 0x00fa5490 | 0x00fa5440 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:8815 |
| `cTerrainSphere::AddModelsAndEffects` | 0x00fa7010 | 0x00fa6fc0 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:9435 |
| `cTerrainSphere::PinModelsToTerrain` | 0x00f99520 | 0x00f994c0 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:5369 |
| `GetPropertyAsArray<cSPTransform>` | 0x00fa9040 | 0x00fa8ff0 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:9934 |

**Terrain decals and lighting regions added and removed (with decal update and placement)**

- What the game does: AddDecal and NewDecalLayer create terrain decals (paint or marks on the ground), with 300-byte decal objects and a layer index. AddLightingRegion creates a lighting region (0x1d8 bytes) and registers it with a lighting manager under the name TerrainDecalLightingRegion. RemoveLightingRegion removes one. UpdateLightingRegions and RenderLightingRegion keep them current; ContainsPoint tests a point against a region.
- What a mod could do: Add a decal to the ground at a point (a burn mark, a scorch, a paint spot) or a local lighting region (a glowing patch), and remove it later.
- Suggested Luau API: `game.terrain.addDecal(pos, size, kind) / game.terrain.removeDecal(id) / game.terrain.addLightRegion(pos, radius)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 5 exact, 4 equivalent. Read NewDecalLayer: allocates a 300-byte cTerrainSphereDecal, packs layer<<24|index, stores it in a per-layer vector; ReleaseDecal frees by packed id. Lighting-region functions were not read. Requires the terrain sphere object (g_pTerrainSphere) and a transform. Layer/kind enums not named. Not run in game. Review note: Read NewDecalLayer and ReleaseDecal: matches. Merged the decal update and placement finding in. Value to medium: no known easy way to get the sphere pointer and transform right. Merged: Terrain decal update and placement.
- Data and ids: Decal object size 300 bytes ('Terrain/Sphere/cTerrainSphereDecal'). Lighting region object 0x1d8 bytes ('Terrain/Sphere/cTerrainSphereLightingRegion'). Lighting manager name 'TerrainDecalLightingRegion'. Light decal objects 0x74 bytes.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainSphere::AddDecal` | 0x00fa2920 | 0x00fa28d0 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:7963 |
| `cTerrainSphere::AddDecal` | 0x00fa6a50 | 0x00fa6a00 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:9273 |
| `cTerrainSphere::AddLightingRegion` | 0x00fa6480 | 0x00fa6430 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:9146 |
| `cTerrainSphere::RemoveLightingRegion` | 0x00fa44d0 | 0x00fa4480 | exact | src/game/SPTerrain/SPTerrainSphere.cpp:8329 |
| `cTerrainSphere::UpdateLightingRegions` | 0x00fa6870 | 0x00fa6820 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:9233 |
| `cTerrainSphereLightingRegion::ContainsPoint` | 0x00f9abc0 | 0x00f9ab60 | equivalent | src/game/SPTerrain/SPTerrainSphere.cpp:5566 |
| `cTerrainSphereDecal::GetBBoxForFace` | 0x00fad140 | 0x00fad0f0 | exact | src/game/SPTerrain/SPTerrainSphereDecal.cpp:55 |
| `cTerrainSphereDecal::Init` | 0x00faec70 | 0x00faec20 | exact | src/game/SPTerrain/SPTerrainSphereDecal.cpp:307 |
| `cTerrainSphereDecal::UpdateDecal` | 0x00fae800 | 0x00fae7b0 | exact | src/game/SPTerrain/SPTerrainSphereDecal.cpp:225 |

**Terrain brush ArgScript commands (paint, life, rate, texture, condition, size)**

- What the game does: The terrain brush command set is registered at system start. Brush commands Execute with parsed options: ribbon (ribbon brush), life, rate, texture, cond (condition), size, and group brush and brush effect commands. Options include cap, numTiles, numSteps, numTextureStrips, numSkip, draw, vary, offset, gaussian, cube and falloff. Brush effect gets its shape from a description read from a stream.
- What a mod could do: Write or read terrain brush scripts (the same text the game uses to define how the terrain editor paints). A mod could add a new brush shape, or read the shape parameters of an existing brush.
- Suggested Luau API: `game.terrain.brush.define(name, script) / game.terrain.brush.params(name)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 9 exact. Read from source only. The ArgScript command names themselves are registered from addresses in the slice file and are not all resolved here.
- Data and ids: Options: cap, numTiles, numSteps, numTextureStrips, numSkip, draw, vary, offset, gaussian, cube, falloff. Global option strings 'vary' and 'global'. Allocator tag 'EASTL'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ``anonymous namespace'::cBrushRibbonCommand::Execute` | 0x00f49260 | 0x00f49220 | exact | src/game/SPTerrain/SPTerrainBrushDescription.cpp:435 |
| ``anonymous namespace'::cBrushLifeCommand::Execute` | 0x00f49350 | 0x00f49310 | exact | src/game/SPTerrain/SPTerrainBrushDescription.cpp:456 |
| ``anonymous namespace'::cBrushRateCommand::Execute` | 0x00f49390 | 0x00f49350 | exact | src/game/SPTerrain/SPTerrainBrushDescription.cpp:465 |
| ``anonymous namespace'::cBrushTextureCommand::Execute` | 0x00f493d0 | 0x00f49390 | exact | src/game/SPTerrain/SPTerrainBrushDescription.cpp:474 |
| ``anonymous namespace'::cBrushCondCommand::Execute` | 0x00f49780 | 0x00f49740 | exact | src/game/SPTerrain/SPTerrainBrushDescription.cpp:549 |
| ``anonymous namespace'::cBrushSizeCommand::Execute` | 0x00f4a3b0 | 0x00f4a370 | exact | src/game/SPTerrain/SPTerrainBrushDescription.cpp:689 |
| ``anonymous namespace'::cGroupBrushCommand::Execute` | 0x00f48b50 | 0x00f48b10 | exact | match/synth/member_call_deref_then_member_call.cpp |
| `SWARM_TerrainBrushAddCommands` | 0x00f4ac10 | 0x00f4abd0 | exact | match/slices/s00f4ac10/s00f4ac10.cpp |
| `ReadDescription` | 0x00f4adf0 | 0x00f4adb0 | exact | match/slices/s00f4aaf0/s00f4aaf0.cpp |

**Terrain brush effect: ribbon build, imprint and apply**

- What the game does: The brush effect builds a ribbon brush from its description (BuildRibbonBrush), sets its transform, imprints it on the height data at a position, and applies it with an intensity and random vary factor (ApplyBrush, ApplyGlobalBrush). SetParam sets one brush parameter by id.
- What a mod could do: Apply a terrain brush from a script (raise, lower or smooth ground at a point with a set intensity). Useful for scripted terrain changes such as craters or roads.
- Suggested Luau API: `game.terrain.brush.apply(pos, {intensity=0.5, size=10})`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 equivalent, 4 exact. Read from source only; not tried in game. Terrain brush application may run from the editor path only; the caller set is not fully traced.
- Data and ids: Brush effect parameter ids passed to SetParam. Vary is random in a range.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cTerrainBrushEffect::BuildRibbonBrush` | 0x00f4d9c0 | 0x00f4d980 | equivalent | src/game/SPTerrain/SPTerrainBrushEffect.cpp:36 |
| `(unnamed)` | 0x00f4ef20 | 0x00f4eee0 | exact | src/game/SPTerrain/SPTerrainBrushEffect.cpp:40 |
| ``anonymous namespace'::cBrushEffectCommand::Execute` | 0x00f4aaf0 | 0x00f4aab0 | exact | match/slices/s00f4aaf0/s00f4aaf0.cpp |
| ``anonymous namespace'::cBrushEffectCommand::OnEndBlock` | 0x00f4abc0 | 0x00f4ab80 | exact | match/slices/s00f4aaf0/s00f4aaf0.cpp |
| ``anonymous namespace'::cBrushSizeCommand::Execute` | 0x00f4a3b0 | 0x00f4a370 | exact | src/game/SPTerrain/SPTerrainBrushDescription.cpp:689 |

**Terrain editor state, message hooks, height readback and face draw**

- What the game does: The terrain editor (a singleton, reached through SP::TerrainEditor) holds brush shader data, render batches and the raster height buffers. Init sets render-job limits (100 ms per render job). HandleMessage reacts to message 0x1216ec2 (refresh) and 0x1216ec4 (texture type), 0x12d74a2 (texture set from an app resource) and 0x24e5e7f (shader table update). GetRasterHeightValueAtPosition and GetWaterCondValue read the terrain height and water condition at a position for the editor. TessellateBrush and UpdateCPUFromGPU build and read back the brush mesh.
- What a mod could do: Hook the editor refresh message, read height and water under the cursor, or read the 100 ms render budget. A mod could react when the planet editor refreshes.
- Suggested Luau API: `ribosome.on('terrain.editorRefresh', fn) / game.terrain.heightAt(pos) / game.terrain.waterCondition(pos)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 4 exact, 5 equivalent, 1 complete-not-exact. Read from source only; not tried in game. TessellateBrush is complete but not byte-exact, so its mesh output is less certain. The editor paths run on the render thread.
- Data and ids: Messages 0x1216ec2, 0x1216ec4, 0x12d74a2, 0x24e5e7f. Render job time budget 100.0 ms. Temporary extract buffers 'Terrain/TerrainEditor/TempExtractBuffer0' and '1'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `TerrainEditor` | 0x00f48a70 | 0x00f48a30 | exact | src/game/SPTerrain/_at_00f40000.cpp:810 |
| `cTerrainEditor::HandleMessage` | 0x00f69e50 | 0x00f69e00 | equivalent | src/game/SPTerrain/SPTerrainEditor.cpp:2473 |
| `cTerrainEditor::Init` | 0x00f69a30 | 0x00f699e0 | equivalent | src/game/SPTerrain/SPTerrainEditor.cpp:2372 |
| `cTerrainEditor::GetWaterCondValue` | 0x00f678d0 | 0x00f67880 | exact | src/game/SPTerrain/SPTerrainEditor.cpp:1858 |
| `cTerrainEditor::GetRasterHeightValueAtPosition` | 0x00f67aa0 | 0x00f67a50 | equivalent | src/game/SPTerrain/SPTerrainEditor.cpp:1899 |
| `cTerrainEditor::TessellateBrush` | 0x00f687f0 | 0x00f687a0 | complete-not-exact | src/game/SPTerrain/SPTerrainEditor.cpp:2218 |
| `cTerrainEditor::UpdateCPUFromGPU` | 0x00f6bd70 | 0x00f6bd20 | equivalent | src/game/SPTerrain/SPTerrainEditor.cpp:3146 |
| `(unnamed)` | 0x00f6bc10 | 0x00f6bbc0 | exact | src/game/SPTerrain/SPTerrainEditor.cpp:3107 |
| `cTerrainEditor::ClearHeightTextures` | 0x00f67da0 | 0x00f67d50 | exact | src/game/SPTerrain/SPTerrainEditor.cpp:1979 |
| `cTerrainEditor::DrawLayer` | 0x00f6b9a0 | 0x00f6b950 | equivalent | - |

**Terrain subsystem start-up, ArgScript command registration and the terrain script command group**

- What the game does: At system start (FUN_00fc19a0) the terrain system sets up three ArgScript command sets: brush, script and distribute, each with its create, add-commands and destroy handlers. It also calls the terrain setup routines, sets the map emit colour name at index 3 to 'coriolis', and registers the model-manager and effects callbacks used by the terrain.
- What a mod could do: Know where the terrain scripting commands are registered. A mod that adds its own terrain brush or distribute commands would hook this start-up.
- Suggested Luau API: `ribosome.on('terrain.systemInit', fn) / game.terrain.registerCommand(name, handler)`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 6 exact. Read from source only. The start-up calls FUN_00f7be60, FUN_00f580f0 and FUN_00f61a70 are not in this batch and were not read.
- Data and ids: ArgScript groups: brush, script, distribute. Emit colour slot 3 named 'coriolis'. Model manager id 0x3fbae24 used for vertical offset.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00fc19a0 | 0x00fc1960 | exact | src/game/SPTerrain/SPTerrainSystem.cpp:149 |
| `cTerrainSystem::Init` | 0x00fc1c70 | 0x00fc1c30 | exact | src/game/SPTerrain/SPTerrainSystem.cpp:209 |
| `cTerrainSystem::cTerrainSystem` | 0x00fc1c00 | 0x00fc1bc0 | exact | match/slices/s00fc10d0/s00fc10d0.cpp |
| `(unnamed)` | 0x00fc1ba0 | 0x00fc1b60 | exact | src/game/SPTerrain/SPTerrainSystem.cpp:194 |
| `(unnamed)` | 0x00f52b70 | 0x00f52b40 | exact | src/game/SPTerrain/_at_00f523a0.cpp:13 |
| `SWARM_TerrainScriptAddCommands` | 0x00f94d00 | 0x00f94ca0 | exact | src/game/SPTerrain/SPTerrainScriptDescription.cpp:18 |

**Terrain paint, scatter and smooth helpers**

- What the game does: RasterState::Assign and Construct set a stage value in an embedded state. TerraPaint, TerraScatter and TerraSmooth are helpers used when editing or shaping the terrain: paint blends a value using a normal, scatter spreads items on a point, and smooth averages a list of items with a normal.
- What a mod could do: A terrain edit API (paint a texture, scatter props, smooth a patch) for a planet or editor tool.
- Suggested Luau API: `terrain.paint(pos, value); terrain.scatter(pos, count); terrain.smooth(pos)`
- Value / difficulty: low / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 3 equivalent, 1 exact. The brush semantics (radius, falloff) are not traced. Editing terrain at runtime may need the terrain editor state too. No game testing.
- Data and ids: None named in the batch.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00fc2870 | 0x00fc2830 | equivalent | src/game/SPTerrain/_at_00fc0000.cpp:74 |
| `(unnamed)` | 0x00fc2ab0 | 0x00fc2a70 | equivalent | src/game/SPTerrain/_at_00fc0000.cpp:112 |
| `(unnamed)` | 0x00fc2c70 | 0x00fc2c30 | equivalent | src/game/SPTerrain/_at_00fc0000.cpp:160 |
| `(unnamed)` | 0x00fc27e0 | 0x00fc27a0 | exact | src/game/SPTerrain/_at_00fc0000.cpp:50 |

**Terrain distribution: effects and resources scattered by height, slope and distance**

- What the game does: Terrain distribution places effects (flora, resources, props) on terrain cells. The ArgScript commands define levels (up to 5), an active distance, a vertical weight (facing), height ranges, the type and resource to place, and an override set. The distribution grid (cDistGrid) activates cells near the camera, updates types up the tree, and starts or stops the effects in each cell. A debug command toggles drawing of heights, types and active cells.
- What a mod could do: Change where scattered items spawn on a planet (height range, slope, distance from the camera), add a new distribution level, or read which cells are active. A mod could place a custom effect by terrain type.
- Suggested Luau API: `game.terrain.distribute.setLevel(level, {distance=..., heightRange=...}) / game.terrain.distribute.debug(flags)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 6 exact, 2 equivalent. Read from source only; not run in game. The ArgScript command names are read from the registration code; the exact script text the game ships with is not checked here. Review note: Name-only; lowered value.
- Data and ids: ArgScript command names 'terrainDistribute' and 'effect' (group registration). Options: showLevels, heights, types, active, heightRange, type, resource, overrideSet, verticalWeight. Levels 0 to 4.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SWARM_TerrainDistributeAddCommands` | 0x00f63650 | 0x00f63610 | exact | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:573 |
| ``anonymous namespace'::cTerrainDistributeEffectCommand::Execute` | 0x00f63b40 | 0x00f63b00 | exact | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:724 |
| `(unnamed)` | 0x00f63280 | 0x00f63240 | exact | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:463 |
| `(unnamed)` | 0x00f632f0 | 0x00f632b0 | exact | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:480 |
| ``anonymous namespace'::cTDEffectCommand::Execute` | 0x00f636f0 | 0x00f636b0 | equivalent | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:593 |
| `ReadDescription` | 0x00f63d00 | 0x00f63cc0 | exact | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:766 |
| `WriteDescription` | 0x00f63120 | 0x00f630e0 | exact | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:402 |
| `cTerrainDistributeInfo::SetInfoFromProps` | 0x00f62ea0 | 0x00f62e70 | equivalent | src/game/SPTerrain/SPTerrainDistributeDescription.cpp:337 |

**Distribution grid cell activation and effect start/stop**

- What the game does: cDistGrid::ActivateCell and UpdateCell and the cell list (slot vector) decide which cells are live; DeactivateCell removes them. cTerrainDistributeEffect::Start, Stop, Shutdown and SetTransforms, SetFloatParams and SetIntParams drive the effect in each cell. SetTerrainMapSet and SetIsVisible connect the grid to the planet maps and to visibility.
- What a mod could do: React to a cell being activated or removed, or read how many scattered effects are active near the camera (a density reading for a mod).
- Suggested Luau API: `ribosome.on('terrain.cellActivated', fn) / game.terrain.activeCellCount()`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 equivalent, 7 exact, 1 complete-not-exact. Read from source only. Several cell functions have no source file in the TSV (dev names only), so the exact lifecycle is partly inferred. Hooking per-cell events could be costly in a hot loop.
- Data and ids: Cell active list (slot vector of cActiveCellInfo). Effect float and int params set by name-free slots.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cDistGrid::ActivateCell` | 0x00f66560 | 0x00f66510 | equivalent | - |
| `cDistGrid::UpdateCell` | 0x00f667e0 | 0x00f66790 | equivalent | - |
| `cDistGrid::DeactivateCell` | 0x00f65a10 | 0x00f659c0 | exact | match/slices/s00f65070/s00f65070.cpp |
| `cDistGrid::UpdateTypesUp` | 0x00f65640 | 0x00f655f0 | complete-not-exact | - |
| `cTerrainDistributeEffect::Start` | 0x00f65fa0 | 0x00f65f50 | exact | match/slices/s00f65070/s00f65070.cpp |
| `cTerrainDistributeEffect::Stop` | 0x00f658a0 | 0x00f65850 | exact | match/slices/s00f65070/s00f65070.cpp |
| `cTerrainDistributeEffect::SetTransforms` | 0x00f65150 | 0x00f65100 | exact | match/slices/s00f65070/s00f65070.cpp |
| `cDistGrid::SetTerrainMapSet` | 0x00f64180 | 0x00f64130 | exact | match/slices/s00f63a50/s00f63a50.cpp |
| `cTerrainDistributeEffect::SetIsVisible` | 0x00f64270 | 0x00f64220 | exact | match/slices/s00f63a50/s00f63a50.cpp |
| `cDistGrid::Stop` | 0x00f65360 | 0x00f65310 | exact | match/slices/s00f65360/s00f65360.cpp |

**Ground cover and terrain effect maps**

- What the game does: RegisterTerrainEffectMaps and GroundCoverAddCommands (in match/slices) register the effect commands that terrain uses for ground cover (plants and rocks that scatter on the surface). RenderStream and the particle version callbacks (v04, v08, v28, v2c) draw the effects. This is the link between the terrain and the effects system.
- What a mod could do: Add ground-cover effects to a planet by registering new effect maps, or read which maps the terrain uses.
- Suggested Luau API: `planet.addGroundCover(effectName, density)`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact. These are in match/slices (less readable). Their bodies were not read in full. No game testing.
- Data and ids: Effect map registration.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f717b0 | 0x00f71760 | exact | match/slices/s00f717b0/s00f717b0.cpp |
| `(unnamed)` | 0x00f74480 | 0x00f74430 | exact | match/slices/s00f74180/s00f74180.cpp |

**Terrain sphere mesh, decals and atmosphere rendering**

- What the game does: _at_00fa0000 builds the planet's terrain sphere mesh (SetupTerrainMesh, cTerrainMeshListHolder Create and Destroy), an atmosphere mesh (InitTerrainAtmosphereMesh and BuildAtmosphereVertices), and marks quads or indices dirty for a face (MarkVerticesDirty, MarkIndicesDirty, ClearAboveBelowRange). cTerrainSphereDecal and DecalHost manage decals on the sphere, and cViewFaceCover updates which faces are visible for the view.
- What a mod could do: Read which planet face is in view, add decals to the planet surface, or change the atmosphere's mesh (a visible-haze hook). A mod could also draw extra marks on the planet.
- Suggested Luau API: `planet.visibleFaces(); planet.addDecal(pos, normal, size); planet.setAtmosphereColor(color)`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 5 equivalent, 2 exact. The atmosphere color source is not traced in this batch. The sphere face numbering is not named. No game testing.
- Data and ids: Face and row/col indices in the quad grid. Atmosphere vertices built per quad.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00faef10 | 0x00faeec0 | equivalent | src/game/SPTerrain/_at_00fa0000.cpp:1009 |
| `(unnamed)` | 0x00faef90 | 0x00faef60 | exact | src/game/SPTerrain/_at_00fa0000.cpp:1024 |
| `(unnamed)` | 0x00faf220 | 0x00faf1f0 | equivalent | src/game/SPTerrain/_at_00fa0000.cpp:1116 |
| `(unnamed)` | 0x00fadc20 | 0x00fadbd0 | equivalent | src/game/SPTerrain/_at_00fa0000.cpp:858 |
| `(unnamed)` | 0x00fad730 | 0x00fad6e0 | equivalent | src/game/SPTerrain/_at_00fa0000.cpp:712 |
| `(unnamed)` | 0x00fad000 | 0x00facfb0 | exact | src/game/SPTerrain/_at_00fa0000.cpp:638 |
| `(unnamed)` | 0x00faf140 | 0x00faf110 | equivalent | src/game/SPTerrain/_at_00fa0000.cpp:1092 |

**Terrain cursor singleton and view**

- What the game does: SP::GetGameTerrainCursor returns a lazily created singleton cursor (a message handler). The cursor view shows or hides its model from a flag and orients it to the planet surface each tick. The cursor keeps a list of selectable objects and handles rectangle selection.
- What a mod could do: Read where the player's cursor is on a planet, or hook the selectable list.
- Suggested Luau API: `game.cursor.planetPosition()`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 exact, 1 equivalent. Cursor position maths was not traced; surface orientation uses the planet model call.
- Data and ids: Cursor visibility flag bit 15 of the record; owner call 0xbc

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `GetGameTerrainCursor` | 0x00b30d70 | 0x00b30eb0 | exact | src/game/SPGonzago/SPGameTerrainCursor.cpp:345 |
| `cGameTerrainCursorView::HandleSimulationUpdate` | 0x00e8d880 | 0x00e8d860 | equivalent | src/game/SPGonzago/SPGameTerrainCursorView.cpp:213 |

### Planet records, progress, artifacts and bodies

The record the game keeps for each planet in space (type, orbit, tech level, scan state, artifacts, commodity nodes) and the sim classes that run a planet in play.

**Planet type, orbit and name row**

- What the game does: GetPlanetType returns the planet's type (default 2 if no record). GetOrbit returns the orbit data block (or a default). The name-row getter picks a display-name row from the ring type and planet type. Citizen-species reading goes through the world object.
- What a mod could do: Read a planet's type or orbit for logic, or pick display names for UI.
- Suggested Luau API: `game.planet(id).type() ; game.planet(id).orbit()`
- Value / difficulty: medium / easy
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 4 exact. GetRingEffect's dev name does not match its body (the body returns a name row). GetCitizenSpecies delegates to the world object. Not tried in the game.
- Data and ids: Planet record: type at +0x28, ring type at +0xac, orbit block at +0x30. Name rows are a global table.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanet::GetPlanetType` | 0x00c70880 | 0x00c70a20 | exact | src/game/SPGonzago/SPPlanet.cpp:8912 |
| `cPlanet::GetOrbit` | 0x00c708a0 | 0x00c70a40 | exact | src/game/SPGonzago/SPPlanet.cpp:8918 |
| `cPlanet::GetRingEffect` | 0x00c707f0 | 0x00c70990 | exact | src/game/SPGonzago/SPPlanet.cpp:8894 |
| `cPlanet::GetCitizenSpecies` | 0x00c70860 | 0x00c70a00 | exact | src/game/SPGonzago/SPPlanet.cpp:8906 |

**Set a planet record's political owner**

- What the game does: SetPoliticalIDForPlanetRecord writes a political ID into the planet record's world object and looks up the star manager with the same ID.
- What a mod could do: Change which empire owns a planet record from script.
- Suggested Luau API: `game.planet(id).setOwner(empireId)`
- Value / difficulty: low / hard
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 1 partial. Read the body: it only calls a Set on the planet's world object and a star-manager lookup (unused result); the second argument is unused. The 'political ID' meaning is a guess. Not tried in game. Review note: Read body: very thin, lowered to low; semantic claim unsupported.
- Data and ids: Political ID field on the world object.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SetPoliticalIDForPlanetRecord` | 0x00c737a0 | 0x00c73940 | partial | src/game/SPGonzago/SPPlanet.cpp:9389 |

**Planet scan and visibility flags**

- What the game does: SetPlanetVisibility sets a visibility flag on a planet. Explored returns whether the planet is marked explored in the current terrain sphere. GetPtolemaicPosition returns a position on the planet's Ptolemaic orbit.
- What a mod could do: Mark a planet explored or visible from a mission script, or read exploration for progress checks.
- Suggested Luau API: `game.planet(id).isExplored() ; game.planet(id).setVisible(true)`
- Value / difficulty: medium / easy
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact, 2 equivalent. Visibility setter's effect on the UI is not traced. Not tried in the game.
- Data and ids: Explored check goes through the current terrain sphere's explored table.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cPlanet::Explored` | 0x00c73250 | 0x00c733f0 | exact | src/game/SPGonzago/SPPlanet.cpp:9151 |
| `cPlanet::SetPlanetVisibility` | 0x00c719d0 | 0x00c71b70 | equivalent | - |
| `cPlanet::GetPtolemaicPosition` | 0x00c71bf0 | 0x00c71d90 | equivalent | - |
| `cPlanet::PlanetFlagTest` | 0x00c71400 | 0x00c715a0 | exact | match/slices/s00c709d0/s00c709d0.cpp |

**Set a planet's tech level**

- What the game does: SetPlanetTechLevel (FUN_00c706d0) stores the new level at self+0x194 (mTechLevel_194). If the old level was 5 and the new one is not, it detaches the planet from the empire (FUN_00c35810) and sends a comm manager message. Levels 0 and 1 call FUN_00b8de60 and FUN_00b8df20 on the planet. When this is the active planet and the game mode is space it posts message 0x490d429. Afterwards it calls FUN_00c8b5e0 and may call FUN_00bb9b90 with a zero key if a FUN_00bb9ae0 count is below 2.
- What a mod could do: Force a planet's tech level for scripted progression, or react when a planet leaves tech level 5.
- Suggested Luau API: `game.planet(id).setTechLevel(n) ; ribosome.on('planet.techChanged', fn)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 1 exact. Side effects (empire detach, comm message, refresh calls) are the parts a script would need to reproduce or preserve. Not tried in the game. Review note: Read the whole body. Corrected: also posts message 0x490d429 in space mode and has trailing refresh calls. Field offset 0x194 is used consistently in the body. Value to medium.
- Data and ids: Tech level field on the planet sim object (mTechLevel, offset 0x194 in the lifted code). Level 5 is special-cased. Message sent via CommManager with the planet's comm context.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `SetPlanetTechLevel` | 0x00c706d0 | 0x00c70870 | exact | src/game/SPGonzago/SPPlanet.cpp:9922 |

**BlowUpPlanet drops a planet to tech level 0 and unlocks achievements**

- What the game does: BlowUpPlanet returns early if a guard check (FUN_01021080) is non-zero. Otherwise it fetches the planet record, calls SortBanners, calls FUN_00b8d950(1) on the record, then calls FUN_00c706d0(rec, 0), which is SetPlanetTechLevel with level 0 (see the tech-level finding). It unlocks achievement 0x5c54d48f, and 0xc280a311 when a banner comparison matches, posts message 0x57779cbb, and finishes with terrain-side calls (FUN_00fde3e0). It does not itself delete terrain; the destruction is tech-level reset plus the effect message.
- What a mod could do: Trigger the planet blow-up (the Planet Buster style destruction) from a script or hotkey by calling it from a hook; use it as a template for forced planet events.
- Suggested Luau API: `game.debug.blowUpPlanet(); game.achievements.unlock(id)`
- Value / difficulty: medium / easy
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 1 partial, 1 exact. Verified the body, but the earlier claim that it is a developer-only routine is unsupported; who calls it is not shown. What message 0x57779cbb does is unread. Partial status. Not run in game. Review note: Read BlowUpPlanet: it calls SetPlanetTechLevel(rec,0) and unlocks achievements; rewrote the description, which had muddled banner sorting and called it a dev routine.
- Data and ids: Achievement IDs 0x5c54d48f, 0xc280a311; chain of ten awards in the achievement routine (ids 0x7d7b59e8, 0xda2fec0e, ... 0x5ae3a08a) and 0x99bb05bb as the final award; 0xaf2819b8 for a set of four controllers.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `BlowUpPlanet` | 0x01004e50 | 0x01004cf0 | partial | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:2695 |
| `(unnamed)` | 0x01005d80 | 0x01005c20 | exact | src/game/SPGonzago/SPSimulatorSpaceGame.cpp:3052 |

**Per-planet commodity nodes created and reconciled on load**

- What the game does: FUN_00bbfeb0 creates one commodity node object per noun in a planet's game-data vector and attaches it to the planet. FUN_00bbff40 walks the other planet records, matches each to its entry, and updates the node state (state greater than 0 updates the node, otherwise the state is set). FUN_00bc0000 assigns entries to nodes by position, using a sorted search over the planet's entries.
- What a mod could do: Read the commodity or resource nodes on a planet and their states, or change a node state after load.
- Suggested Luau API: `game.planet.nodes() ; node.state`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact, 1 equivalent. Field meanings (what a state value means) are inferred from comparisons, not named.
- Data and ids: Node state field at +0x1ec, commodity node data allocation tag 'Simulator/cCommodityNodeData'

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00bbfeb0 | 0x00bc0020 | exact | src/game/SPGonzago/_at_00bb0000.cpp:1852 |
| `(unnamed)` | 0x00bbff40 | 0x00bc00b0 | exact | src/game/SPGonzago/_at_00bb0000.cpp:1872 |
| `(unnamed)` | 0x00bc0000 | 0x00bc0170 | equivalent | src/game/SPGonzago/_at_00bc0000.cpp:2394 |

**Add an artifact record to a planet**

- What the game does: AddArtifact builds a 0x2c-byte record (item key, type, flags from two bytes and the planet's flags) and appends it to the planet's record vector, growing it if full. The record is later read by the artifact code.
- What a mod could do: Place a new artifact on a planet at a chosen position with chosen flags.
- Suggested Luau API: `game.planet(id).addArtifact({type=..., key=...})`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 equivalent. Field meanings are guessed from the layout. Equivalent, not exact. Not tried in the game.
- Data and ids: Record layout: key at +0x00, two ints at +0x04/+0x08, +0x0c, uint16 at +0x10, bytes at +0x12 and +0x28, float at +0x14. The flag bits are computed from the two byte arguments.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `AddArtifact` | 0x00c731a0 | 0x00c73340 | equivalent | src/game/SPGonzago/SPPlanet.cpp:9105 |

**Artifact type, property list and charges (with rarity check)**

- What the game does: cArtifact::Set stores the item key, charge count and moved flag; if the item type changed it looks up the property list id by type in gItemPropertyListIDByType and swaps the artifact's property list. FUN_00c74ca0 reads property 0x34f1a4f from the artifact's property list as a key and returns whether its first word equals 0x7ecbe6f5 (a rarity or special-item check; meaning inferred).
- What a mod could do: Change an artifact's type or charges at runtime, which also changes its stats through the property list.
- Suggested Luau API: `game.artifact(id).setType(t, charges)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 2 exact. Table contents are not read here. Not tried in the game. Review note: Read Set and the rarity check: both match. Merged the rarity finding in. Merged: Artifact rarity check.
- Data and ids: Table gItemPropertyListIDByType (address 0x01578c1c) maps item type to a property list ID. Fields: mItemID, mChargeCount, mHasMoved, mItemType, mPropertyList.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPPlanetaryArtifact::Set` | 0x00c74d30 | 0x00c74ed0 | exact | src/game/SPGonzago/SPPlanetaryArtifact.cpp:385 |
| `cSPPlanetaryArtifact::IsRare` | 0x00c74ca0 | 0x00c74e40 | exact | src/game/SPGonzago/SPPlanetaryArtifact.cpp:374 |

**Planetary artifact health and destruction**

- What the game does: Artifact health starts at the colony-object health value from the space combat tuning. TakeHit applies damage through the combatant base. When the artifact's state reaches its dead value and its type is the special one, it is removed from the planet's artifact list and its noun is removed from the noun manager.
- What a mod could do: Make artifacts easier or harder to destroy, react to an artifact being destroyed, or remove one from a planet.
- Suggested Luau API: `ribosome.on('artifact.destroyed', fn) ; game.artifact(id).setHealth(n)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact, 1 partial. The SPPlanetaryArtifact file calls TakeHit on the combatant base; the cSPToolObject variant is only partially recovered. Not tried in the game.
- Data and ids: Health fields m534 and m540 set from the tuning getter GetColonyObjectHealth. Dead state is i34 == 2; special type is m150 == 4. Removal uses RemoveArtifact on the planet record at offset 0x13c.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPToolObject::cSPToolObject` | 0x00c74950 | 0x00c74af0 | exact | src/game/SPGonzago/SPPlanetaryArtifact.cpp:257 |
| `cSPPlanetaryArtifact::TakeHit` | 0x00c74c20 | 0x00c74dc0 | exact | src/game/SPGonzago/SPPlanetaryArtifact.cpp:359 |
| `cSPToolObject::TakeHit` | 0x00c74e80 | 0x00c75020 | partial | - |

**Spawn a planetary artifact and run the genesis device**

- What the game does: SpawnArtifact creates a planetary artifact from parameters (cArtifactParams). UpdateGenesisDevice runs the genesis device on the planet each update.
- What a mod could do: Spawn a custom artifact at a chosen spot; hook the genesis device to add an effect.
- Suggested Luau API: `game.planet.spawnArtifact(params)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 2 equivalent. Source only; artifact parameter fields not mapped. Review note: Read SpawnArtifact: creates noun 0x2dd8c42, fetches 0x2dd8c33, sets key/charges, picks a random valid surface position (up to 100 tries) when none is given. UpdateGenesisDevice not read.
- Data and ids: cArtifactParams struct.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPSimPlanetHighLOD::SpawnArtifact` | 0x00ff5d20 | 0x00ff5bd0 | equivalent | src/game/SPGonzago/SPSimulatorPlanet.cpp:2376 |
| `cSPSimPlanetHighLOD::UpdateGenesisDevice` | 0x00ff7530 | 0x00ff73e0 | equivalent | - |

**Loot, replacement and reinforcement on a planet fight**

- What the game does: UpdateLoot hands out loot when a fight ends; CreateReplacement and CreateReinforcements spawn units to replace losses or to reinforce a side; AddColony creates a new colony on the planet. CreateReinforcements is only partly read.
- What a mod could do: Change loot tables or reinforcement rules; add a reward hook when a planet fight is won.
- Suggested Luau API: `ribosome.on('planet.loot', fn); game.planet.addColony(...)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact, 1 equivalent, 1 partial. Source only. CreateReinforcements is partial, so its rules are less certain.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPSimPlanetHighLOD::UpdateLoot` | 0x00ffa690 | 0x00ffa540 | exact | src/game/SPGonzago/SPSimulatorPlanet.cpp:3463 |
| `cSPSimPlanetHighLOD::CreateReplacement` | 0x00ffa780 | 0x00ffa630 | equivalent | src/game/SPGonzago/SPSimulatorPlanet.cpp:3501 |
| `cSPSimPlanetHighLOD::CreateReinforcements` | 0x00ff8ad0 | 0x00ff8980 | partial | src/game/SPGonzago/SPSimulatorPlanet.cpp:3165 |
| `cSPSimPlanetHighLOD::AddColony` | 0x00ff9100 | 0x00ff8fb0 | exact | src/game/SPGonzago/SPSimulatorPlanet.cpp:3291 |

**Celestial body orbits and positions**

- What the game does: A celestial body (star, comet, moon) has a mType (kStar, kComet and others), an orbit (a, e, plane axes), a position and a rotation rate. UpdateOrbit picks an angle at random within a range (gOrbitAngle) using the EA random generator and places the body on its orbit. UpdatePosition advances the position through FUN_00fe8780 and then updates the body's effect transform with an orientation (comets face along the orbit normal; spinning bodies rotate around Z by rotation rate times dt). The constructor sets the null orbit for stars.
- What a mod could do: Place or animate custom bodies, change comet orientation, change spin speed, or read a body's position for a mod's UI.
- Suggested Luau API: `game.body(id).position(); game.body(id):set_spin(rate)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 1 equivalent, 2 exact. UpdateOrbit samples an angle at random rather than stepping a fixed orbit, so the orbit behavior the player sees is not fully confirmed here. Not tried in game. Review note: Read UpdateOrbit, ctor, start of UpdatePosition: UpdateOrbit samples a random angle within +-gOrbitAngle and places the body on its ellipse, as described.
- Data and ids: Fields: mType (offset 0x34 in attribute table), mOrbit (0x38), name, rotation rate, hit sphere size (default 1.0), effect pointer. Random range gOrbitAngle.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00bd6300 | 0x00bd6450 | equivalent | src/game/SPGonzago/SPCelestialBody.cpp:391 |
| `(unnamed)` | 0x00bd6410 | 0x00bd6560 | exact | src/game/SPGonzago/SPCelestialBody.cpp:410 |
| `(unnamed)` | 0x00bd6590 | 0x00bd66e0 | exact | src/game/SPGonzago/SPCelestialBody.cpp:433 |

**Time-of-day lookup tables for creatures, tribes and tools**

- What the game does: LayoutTableManager builds lookup tables from property records. Each record is a group of time ranges (converted from fractions of the game day to integer units) that map a slot to a float value. Lookup functions compute the current time of day from the game clock and the time-of-day length, pick a table key from the creature archetype (default hash 0x50a2c197), the tool in hand (0x2d0c5c76 or 0x20bd87a3), or the tribe, then return the value for the slot. Properties are read from two context ids (0xbc20ed3a, 0xcfc92e4b). A property-key map links seven property keys to slot numbers.
- What a mod could do: Give a species a different value at night or in the morning (activity, mood, or whatever the slot means); read the value for a creature at the current time.
- Suggested Luau API: `game.schedule.lookup(entity, slot)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 1 complete-not-exact, 4 exact, 1 equivalent. Read from source only; not tested in game. What each of the seven slots means is not named in the source, so the label is a guess until data is checked. The day length and time-of-day scale come from a global set in the game settings. Review note: Read BuildTables: two context ids and seven property keys mapped to slots as stated (via Vector3 arrays); lookup functions not read. Lowered value since slot meaning is unknown.
- Data and ids: Property context ids 0xbc20ed3a and 0xcfc92e4b; property keys 0x44d93bf0, 0x737e2d79, 0x43c23e71, 0x45cb28e8, 0xa94d6d17, 0xf5f01a87, 0x1e640af0 mapped to slots 0 to 6; default archetype hash 0x50a2c197; tool hashes 0x2d0c5c76 and 0x20bd87a3.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00af1020 | 0x00af0fa0 | complete-not-exact | src/game/SPGonzago/LayoutTables.cpp:434 |
| `(unnamed)` | 0x00af0a60 | 0x00af09e0 | exact | src/game/SPGonzago/LayoutTables.cpp:247 |
| `(unnamed)` | 0x00af0af0 | 0x00af0a70 | exact | src/game/SPGonzago/LayoutTables.cpp:271 |
| `(unnamed)` | 0x00af0bd0 | 0x00af0b50 | equivalent | src/game/SPGonzago/LayoutTables.cpp:300 |
| `(unnamed)` | 0x00af0c90 | 0x00af0c10 | exact | src/game/SPGonzago/LayoutTables.cpp:319 |
| `(unnamed)` | 0x00af13b0 | 0x00af1330 | exact | src/game/SPGonzago/LayoutTables.cpp:524 |

**Grid-cell reservation for placing objects on a planet**

- What the game does: cReservationGrid keeps cells on a planet's grid as reserved so that two objects do not claim the same spot. ReserveRCoord reserves one cell; GetRCluster gathers a cluster of cells around a position; helpers convert positions to grid coordinates and compute grid spread and resolution.
- What a mod could do: Find free spots on a planet for a custom building or spawn; reserve a footprint for a custom structure.
- Suggested Luau API: `game.planet.reserveCell(pos); game.planet.findFreeSpot(pos, radius)`
- Value / difficulty: low / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 3 equivalent, 1 exact. Source only. Ownership of reserved cells by other systems was not traced.
- Data and ids: Map100 and Map121 cell maps keyed by u32 coordinate; cReservedSpot values.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cReservationGrid::ReserveRCoord` | 0x00cc8140 | 0x00cc82c0 | equivalent | src/game/SPGonzago/SPReservationGrid.cpp:140 |
| `cReservationGrid::GetRCluster` | 0x00cc8670 | 0x00cc87f0 | exact | src/game/SPGonzago/SPReservationGrid.cpp:156 |
| `cReservationGrid::RCoordFromPos` | 0x00cc7080 | 0x00cc7200 | equivalent | - |
| `cReservationGrid::ComputeGridResolution` | 0x00cc7830 | 0x00cc79b0 | equivalent | - |

**Planet area event dispatch**

- What the game does: FUN_00b23ab0 (noun manager message handler) handles two messages. Message 0x182c582 carries a position (floats at msg+0x08/+0x10/+0x18), a radius (msg+0x20) and a value (msg+0x28). When the position is outside the surface it is moved to the surface through DirectionToSurfacePosition. It then loops over the objects in the noun-manager vector for class 0x1186577 and, for each one inside the radius (and not excluded by a v2c() check on interface 0x17f243b), does something with the value. Message 0xf62def calls FUN_00b215a0 when its payload equals 0x2e9c426.
- What a mod could do: Trigger an effect on everything in a radius on a planet (a disaster, a pulse, a scripted blast) from a script.
- Suggested Luau API: `game.planet.areaEvent(pos, radius, value)`
- Value / difficulty: medium / medium
- Trust: Verified in code: the reviewer read the function bodies named in the caveats. Match status of the listed functions: 1 equivalent. Verified the first half of the handler. The per-object action after the distance test was not read, so what 'dispatch the value' does is unconfirmed. Message-field offsets come from the struct (tPlanetEventMsg mfNN) and are only trusted where the function body uses them as above. The same message id 0x182c582 is also posted by the terrain sphere with face and size data (see the terrain handler finding), so the payload meaning may differ by sender. Dev name missing. Review note: Read the handler start: fields and the surface projection match. Lowered value: the per-object effect is unread, 'disaster' use is speculation.
- Data and ids: Messages 0x182c582 (position, radius at msg+0x20, value at msg+0x28), 0xf62def; object vector class 0x1186577; payload 0x2e9c426

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00b23ab0 | 0x00b23a90 | equivalent | src/game/SPGonzago/SPGameNounManager.cpp:3496 |

### Camera, cinematics and effects

Camera controllers and the effects and particle code that draw on a planet.

**Planet-approach camera, collision handling and locked look**

- What the game does: When the UFO approaches a planet, the camera uses the approach tuning to pull toward the surface. HandleObjectCollision keeps the camera clear of objects. UpdateLockedLookCam holds a fixed view on a target. OnNewUFODestination runs when the UFO is given a new destination. Follow and free-cam variants are unnamed in the batch.
- What a mod could do: Hook new destinations to add tutorial prompts, or change how the camera frames a planet on approach.
- Suggested Luau API: `ribosome.on('ufo.destinationSet', fn); camera.setFollowMode('free')`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 2 exact, 3 equivalent. Follow and free-cam functions have no source line in the batch file. Not tried in game.
- Data and ids: Planet approach tuning keys listed in the camera tuning finding.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cSPSpacePlanetCameraController::OnNewUFODestination` | 0x0101b9e0 | 0x0101b890 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:2754 |
| `cSPSpacePlanetCameraController::HandleObjectCollision` | 0x0101c780 | 0x0101c630 | equivalent | src/game/SPGonzago/SPSolarSystemCameraController.cpp:3126 |
| `cSPSpacePlanetCameraController::UpdateLockedLookCam` | 0x0101ec40 | 0x0101eaf0 | exact | src/game/SPGonzago/SPSolarSystemCameraController.cpp:3258 |
| `cSPSpacePlanetCameraController::UpdateFollowCam` | 0x0101d130 | 0x0101cfe0 | equivalent | - |
| `cSPSpacePlanetCameraController::UpdateFreeCam` | 0x0101ed80 | 0x0101ec30 | equivalent | - |

**Cinematic app mode for planet-model scenes**

- What the game does: cGameCinematicsAppMode is an app mode that plays scenes on the planet model. Init and Activate set up the lighting, models and renderer. HandleMessage reacts to messages 0x49102f1 (set a value of 0.5 on the planet object), 0x462ade4 (same with a stored float), 0x4065b23 (store a float property, call the renderer, stop the game time and call the persistence manager), 0x44f1189 (persistence call), 0x48a74e4 (read and set a float property and call the terrain function), and 0x4ebaca5 (normalize a vector and call the planet model). Deactivate and the destructor tear it down.
- What a mod could do: Hook a cinematic to add camera or lighting effects, or trigger a scene through its messages.
- Suggested Luau API: `ribosome.on('cinematic.message', fn) and game.cinematic.play(id)`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 5 exact, 1 equivalent. Each message's meaning is inferred from the calls; scene names are not identified.
- Data and ids: Messages 0x49102f1, 0x462ade4, 0x4065b23, 0x44f1189, 0x48a74e4, 0x4ebaca5. Float property 0x13d7382 (on app-properties list g_015fd918). Model key 0x487b104.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `cGameCinematicsAppMode::Init` | 0x00eb2520 | 0x00eb24f0 | exact | src/game/SPGonzago/SPGameCinematics.cpp:198 |
| `cGameCinematicsAppMode::Activate` | 0x00eb2990 | 0x00eb2960 | exact | src/game/SPGonzago/SPGameCinematics.cpp:366 |
| `cGameCinematicsAppMode::Deactivate` | 0x00eb2c70 | 0x00eb2c40 | exact | src/game/SPGonzago/SPGameCinematics.cpp:460 |
| `cGameCinematicsAppMode::HandleMessage` | 0x00eb2600 | 0x00eb25d0 | equivalent | src/game/SPGonzago/SPGameCinematics.cpp:242 |
| `cGameCinematicsAppMode::HandleSimulationUpdate` | 0x00eb23d0 | 0x00eb23a0 | exact | src/game/SPGonzago/SPGameCinematics.cpp:139 |
| `cGameCinematicsAppMode::OnKeyDown` | 0x00eb2370 | 0x00eb2340 | exact | src/game/SPGonzago/SPGameCinematics.cpp:120 |

**Planet-surface effects: flying and surface-snapped effect instances**

- What the game does: Effects::Tick keeps a list of effect instances on a planet. Each has an EffectDef: type 1 flies (follows focus, or steers toward a library direction, or drifts around a disk), types 2 and 3 are snapped to the planet surface, with start delay, lifetime, acceleration, radius, magnitude, scale, two effect IDs and an animation ID. Each tick moves the instance, snaps it to the surface through the planet model, and orients its effect. Interaction passes can spawn secondary effects.
- What a mod could do: Spawn ambient effects on a planet (meteors, dust, flying life) with set lifetime and radius. React to effect spawns.
- Suggested Luau API: `planet.effects.spawn{type=1, lifetime=..., radius=...}`
- Value / difficulty: medium / medium
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 1 equivalent. The batch TSV name RegisterEffectObjectNames does not match the function body, which is Effects::Tick. Which game features spawn these effects is not in this batch. Not tested in game.
- Data and ids: Library ID 0x354a47b (used when useLibrary is set); EffectDef fields type, followFocus, useLibrary, startDelay, lifetime, accel, radius, scale, magnitude, effectIdA, effectIdB, animId.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `RegisterEffectObjectNames` | 0x00ebe3e0 | 0x00ebe370 | equivalent | src/game/SPEngine/SPCommonSwarmIDs.cpp:229 |

**Particle simulation in the terrain module: spawn, init, update, apply**

- What the game does: The SPTerrain _at_00f70000 file holds the particle effect runtime. UpdateParticle ages a particle, takes its emit anchor and position through the effect's rigid transform, and kills it at end of life. SwarmSystem::Spawn and InitParticle2 set a new particle up, cParticlesEffectOld::InitParticle sets its fields, Init (cParticlesEffect) builds the effect from a description, and ApplyEffect (cParticlesEffect::ApplyEffect) steps the whole effect with deltaTime, a level-of-detail factor and stats. AdvanceParticles runs the same simulation in an older layout.
- What a mod could do: Know where particle counts and life are set, so a mod can scale density or lifetime for a whole effect (for example for performance on low-end machines).
- Suggested Luau API: `effect:setDensity(x); effect:setLifetime(x) (only if a clear per-effect knob exists)`
- Value / difficulty: medium / hard
- Trust: Name-only: judged from function names and signatures; the bodies were not read. Match status of the listed functions: 6 equivalent, 2 exact. The file uses an older particle layout and many generated names (SwarmSystem, cParticlesEffectOld); several functions are only partly named. Two particle systems (old and new) seem to coexist; which one the current game uses for each effect was not settled. No game testing.
- Data and ids: Particle fields: life, age, position (struct cParticleBase at +0x08). Effect: mRigidTransform, mSourceTransform.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `(unnamed)` | 0x00f74fe0 | 0x00f74f90 | equivalent | src/game/SPTerrain/_at_00f70000.cpp:2978 |
| `(unnamed)` | 0x00f7caf0 | 0x00f7caa0 | equivalent | src/game/SPTerrain/_at_00f70000.cpp:4298 |
| `(unnamed)` | 0x00f7a6a0 | 0x00f7a650 | exact | src/game/SPTerrain/_at_00f70000.cpp:3634 |
| `(unnamed)` | 0x00f7a5d0 | 0x00f7a580 | equivalent | src/game/SPTerrain/_at_00f70000.cpp:3608 |
| `(unnamed)` | 0x00f79bf0 | 0x00f79ba0 | equivalent | src/game/SPTerrain/_at_00f70000.cpp:3472 |
| `(unnamed)` | 0x00f7afd0 | 0x00f7af80 | equivalent | src/game/SPTerrain/_at_00f70000.cpp:3737 |
| `(unnamed)` | 0x00f7d3d0 | 0x00f7d380 | equivalent | src/game/SPTerrain/_at_00f70000.cpp:4447 |
| `(unnamed)` | 0x00f7d990 | 0x00f7d940 | exact | src/game/SPTerrain/_at_00f70000.cpp:4593 |

### Not useful for mods

- Species key lookups used by the planet sims: Internal hash-table find-or-insert for species keys; no behaviour a modder can use.
- Scenario grid placement: Scenario grid placement from a slice with no named source; unclear role.
- Terrain UI effects and objects statistics: Editor UI statistics; hard to reach and no clear modding use.
- Planet and species placement caches are shared globals: Only notes that caches are globals; no function or API to use.
- Planet impostor models for distant view: Distant-view impostor render models; cosmetic internals, not checked and nothing to script.
- Impostor and static render target setup: Render-target setup; internal rendering plumbing.
- Planet map set construction: Map set constructor; internal construction, nothing a script would call.
- Planet model shutdown: Planet model shutdown; teardown internals.
- A* pathfinding handle release: A* handle release; internal resource cleanup.
- Light set selection on the planet: Light set selection; internal rendering choice.
- Dominant species thumbnail and unscannable species placeholder: Species thumbnail UI placeholder; cosmetic.
- Planet model message handler: Planet model message handler duplicating what other findings already cover; no concrete message payloads.
- Artifact animation on damage: Artifact animation on damage; cosmetic view code.
- Planet debug info: Debug info string accessors; no modding use.
- Planet transform defaults and tuning-value defaults: Default values for transform and tuning; internal initialisation.
- Normalized height map modification counts for effects: Height map modification counts for effects; internal bookkeeping.
- Cube map buffer edge smoothing: Cube map buffer edge smoothing; rendering internals.
- Terrain map set check: Trivial map set presence check.
- Terrain toggle and effect helpers near the effects world: Vague toggle helpers; unchecked and not specific.
- City display owner activates on planet subjects: City display owner activation; UI plumbing.
