## Civilization stage: cities and vehicles

The civilization stage is the city game: the player's civilization owns cities, a money pool and a fleet of vehicles, and trades with, fights or buys the cities of other civilizations. Citizens walk through the cities and react to events, and vehicles follow an order queue under a global AI ticker. Almost all of it is driven by tuning tables, property groups and formula files, plus a set of small functions for money, building costs, diplomacy and vehicle damage. A mod could change the numbers, react to stage and city events, give or take money, override what a build or a hit does, and issue orders to vehicles. Everything below comes from the reviewed findings; "Trust" lines say how much of each was read in the source and what has not been tried in the game.

### Best first

- Civ money (`game.civ.money`, `addMoney`, `spend`): two small functions on exact code, so a sandbox or economy mod is easy to build.
- City-stage events (`civ.enter`, `civ.exit`, `civ.stageStart`, `civ.capture`, `civ.lose`): easy, read from code, and they give scripts the same kind of hook that stage change events already give for other stages.
- City geometry (`game.city(id).contains(pos)`, `radius()`): high value and easy; centre, radius and containment let scripts relate objects to cities.
- Tuning of the city game and of buildings (`game.tuning.get/set`): about 150 named numbers and per-building cost, capacity and money, changed before the city game starts.
- Vehicle damage hook (`vehicle.takeHit`): high value; Ribosome's combat hit events may already cover part of it, which should be checked first.
- Build affordability check (`build.check`) and editor building costs (`editor.buildingCost`): high value, medium difficulty; they let a mod change what things cost and when a build is allowed.
- Diplomacy actions (`game.civ.doAction`, `civ.deal`): one function drives trade, gifts, war, alliance and buying a city, so one hook covers all deals.
- Vehicle order end reasons (`vehicle.orderEnded`): high value and easy; the behavior-tree end reasons are numbered strings that can be passed to a script.
- Vehicle lifecycle (`vehicle.created`, `vehicle.destroyed`): high value, but only named by function name and not read, so it needs checking first.
- Object-link getters and player lookups (`game.civ`, tribes, cities, stars): easy and read from code; most other features need them to find the right civilization or city.

### Money, costs and the economy

Money, build costs and trade are the cheapest values to expose: most are plain fields or small functions.

**Civ money with credit and debt**

- What the game does: Each civ holds mMoney plus two reserve floats (mCredit4ac, mDebt4b0). GetMoney returns mMoney when mUnlimitedMoney is set, otherwise credit + money + debt. SpendMoney subtracts the amount; if the result is negative and money is not unlimited, the shortfall is covered from the two reserve fields (mMoney = credit + mMoney + debt) and both are zeroed.
- What a mod could do: Read the player's money, give or take money, set the unlimited flag for a sandbox mod, or add an income event.
- Luau API suggested: `game.civ.money(civId) read; game.civ.addMoney(civId, amount); game.civ.spend(civId, amount)`
- Access: read-field, write-field, call. Value: high. Difficulty: easy.
- Data: Fields: mMoney, mCredit4ac (+0x4ac), mDebt4b0 (+0x4b0), mUnlimitedMoney flag. Money received through ReceiveMoney(amount, bool) used in DoCivCommAction.
- Trust: verified in code (functions read). Names of the two extra fields are header names; behaviour is credit/debt pooled into money on overdraft. The semantic 'debt' label is a guess. The direct field mMoney is also read in DoCivCommAction. Offsets +0x4ac and +0x4b0 come from header names. Not tried in game.
- Review note: Read GetMoney, SpendMoney. GetMoney returns mMoney alone when the unlimited flag is set, otherwise credit4ac + money + debt4b0 (not 'money plus credit plus debt' in every case). SpendMoney subtracts, and when mMoney goes negative (and not unlimited) sets mMoney = credit + mMoney + debt and zeroes both. So the two fields act as a reserve pool, not debt. 00bef5f0 is ResetValues (sets mValue43c..448), unrelated to money: removed from the function list.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivilization::GetMoney | 0x00bef6d0 | 0x00bef820 | exact | src/game/SPGonzago/SPCivilization.cpp:947 |
| cCivilization::SpendMoney | 0x00bef710 | 0x00bef860 | exact | src/game/SPGonzago/SPCivilization.cpp:956 |

**Read and set civic radius, money, tribe value and flags**

- What the game does: C103 reads and writes a small set of values from the civic and tribe objects. GetValue case 0 returns the civic radius, cases 1, 2 and 5 return differences of stored counters. SetValue case 0 adds civic radius when positive and spends money when negative, then sends a change notice. GetTribeValue and SetTribeValue expose a tribe value, and GetFlag and SetFlag expose one flag.
- What a mod could do: Give or take money from a civ when a build happens, grant civic radius from a script, or show these numbers in a mod panel.
- Luau API suggested: `ribosome.civ.getRadius(), ribosome.civ.addRadius(n), ribosome.civ.spendMoney(n)`
- Access: read-field, write-field, call. Value: medium. Difficulty: medium.
- Data: Value indices: GetValue 0,1,2,4,5; GetTribeValue 0,1,2,7. Calls: AddCivicRadius(float,0), SpendMoney(float), civ getters Civ(), V_bf1fd0, V_bf0c50, V_113ab90.
- Trust: verified in code (functions read). Accessor names are placeholders (V_xxxx). Units of the numbers and which counter is which are inferred. Not tested in game.
- Review note: Read GetValue/SetValue. Case 0 returns civ->GetFloat98() truncated; calling it 'civic radius' is inferred from the AddCivicRadius call in SetValue. SetValue with amount<=0 (including 0) spends money. GetValue case 4 (specialty counter difference) was missing from the text. Accessors V_xxxx are placeholders, so counter meanings are unconfirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| C103::GetValue | 0x00d07bb0 | 0x00d07bf0 | exact | src/game/SPGonzago/_at_00d00000.cpp:384 |
| C103::SetValue | 0x00d07ca0 | 0x00d07ce0 | exact | src/game/SPGonzago/_at_00d00000.cpp:419 |
| C103::GetTribeValue | 0x00d07d70 | 0x00d07db0 | exact | src/game/SPGonzago/_at_00d00000.cpp:458 |
| C103::SetTribeValue | 0x00d07e10 | 0x00d07e50 | exact | src/game/SPGonzago/_at_00d00000.cpp:485 |
| C103::GetFlag | 0x00d07d00 | 0x00d07d40 | exact | src/game/SPGonzago/_at_00d00000.cpp:433 |
| C103::SetFlag | 0x00d07d20 | 0x00d07d60 | exact | src/game/SPGonzago/_at_00d00000.cpp:442 |

**Build affordability check with reason codes**

- What the game does: Given a build request descriptor, the code looks up the requested object's properties and returns an outcome code: 1 OK, 2 blocked by a cost/money check, 4 or 5 blocked by a tribe or empire check, 6 needs a tool file count of 2, 7 blocked by tribe-type (vehicle specialty) check. Each failure writes a localized reason string (string table 0x496bfb26, IDs 0x101 to 0x10c) and a color into the descriptor. A separate version (Obj84D0::Do) returns the same decision as a request/props object.
- What a mod could do: Change which builds are allowed, add a custom reason message, make a build free or disallowed for a tribe, or read the reason a build was refused in a UI for a mod panel.
- Luau API suggested: `ribosome.on('build.check', fn(req) -> code, reason) to override; ribosome.build.canAfford(objectId, tribeId)`
- Access: hook, call, read-field. Value: high. Difficulty: medium.
- Data: Property IDs 0x2196ad5 (kind key), 0x2166464 (uint cost), 0x4294750 (tribe/tool type), 0x64bd903 (uint amount), 0x142462a, 0xfcafd26, 0x2b885df4, 0x42bf8c1d, 0x4d863c8b, 0x81c74dbc, 0x8bfac054 (kind cases). Message strings via StrLoad(0x496bfb26, id) with IDs 0x101-0x10c. Color words 0xff00ff00 and 0xffff0000.
- Trust: verified in code (functions read). Class is named C103 by placeholder, the dev name is absent. Meaning of each property ID and of each return code is inferred from the code, not confirmed against the original source. Reason-string IDs are known but the English text is not read here. Not tested in game.
- Review note: Read CanAffordEmpire and CanAffordTribe: return codes 4/7 and the string-table reasons match; the 6 comes from the file-count != 2 check in CanAffordTribe. C103 is the build-panel object (this+8 is the civic owner), so a hook on these two addresses can change the return value.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| C103::CanAffordTribe | 0x00d082a0 | 0x00d082e0 | equivalent | src/game/SPGonzago/_at_00d00000.cpp:637 |
| C103::CanAffordEmpire | 0x00d07e40 | 0x00d07e80 | equivalent | src/game/SPGonzago/_at_00d00000.cpp:494 |
| Obj84D0::Do | 0x00d084d0 | 0x00d08510 | equivalent | src/game/SPGonzago/_at_00d00000.cpp:706 |
| C103::CanAffordScalar | 0x00d07d50 | 0x00d07d90 | exact | src/game/SPGonzago/_at_00d00000.cpp:451 |
| C103::TribeHasTool | 0x00d081f0 | 0x00d08230 | exact | src/game/SPGonzago/_at_00d00000.cpp:615 |

**Build panel count readout**

- What the game does: FillCounts writes three numbers into text windows of the civic build panel (window IDs 0x62770ed, 0x62770ee, 0x62770ef) using a count format string. CreateLayout builds the panel layout with a fixed key and sets three window colors.
- What a mod could do: Repurpose the readout, or use it as a model for a custom counter panel.
- Luau API suggested: `ui panel hook (low priority)`
- Access: call. Value: low. Difficulty: easy.
- Data: Layout key 0x23ccc8ad, 0x0510a95b, 0x04046410; window IDs 0x53439d0, 0x62770e0-0x62770e2, 0x62770ed-0x62770ef; format string at 0x013f01bc.
- Trust: verified in code (functions read). Purely presentation. Not tested in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| C103::FillCounts | 0x00d07770 | 0x00d077b0 | exact | src/game/SPGonzago/_at_00d00000.cpp:291 |
| C103::CreateLayout | 0x00d078d0 | 0x00d07910 | exact | src/game/SPGonzago/_at_00d00000.cpp:342 |

**Player building and vehicle costs in the community editor**

- What the game does: GetPlayerBuildingCostFromType returns a cost for a building model type and sub-type from the player's empire, with a fallback of 25 for one family and -1 for unknown types. GetPlayerVehicleCostFromType gets the city's civilization and returns a cost per vehicle type. RefreshBuildingCosts writes each model's cost into its property so the palette shows it. The CivicObjectCost tuning name is also used to look up a cost.
- What a mod could do: Read or change what a building or vehicle costs to place, or change the cost displayed in the palette.
- Luau API suggested: `ribosome.on('editor.buildingCost', fn(modelType, subType, cost) return cost end)`
- Access: read-field, write-field, tuning, hook. Value: high. Difficulty: medium.
- Data: Model type keys 0x81c74dbc (building family) and 0x142462a. Cost property 0x2166464. Tuning SPIDFromName CivicObjectCost (level 10). Vehicle type keys 0x7d433fad and similar.
- Trust: verified in code (functions read). Partial reading of GetPlayerBuildingCostFromType. Several cost sources are functions of the civilization and empire. Needs testing in game.
- Review note: Read GetPlayerBuildingCostFromType and RefreshBuildingCosts. Cost is returned by empire-based helpers (FUN_00bcde70/00bcde40/00bcdea0/00bce400); 0x19 fallback applies to the 0x81c74dbc family unknown sub-types, -1 to unknown model types; RefreshBuildingCosts writes the cost into property 0x2166464 of each model. A hook on the first function changes both palette display and placement cost if the game uses it for charging too (GetObjectCost at 00d0abd0 was not read).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetPlayerBuildingCostFromType | 0x00d089d0 | 0x00d08a10 | partial | src/game/SPGonzago/SPCommunityEditor.cpp:4414 |
| SP::cCommunityEditor::GetPlayerVehicleCostFromType | 0x00d08fa0 | 0x00d08fe0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:4590 |
| SP::cCommunityEditor::SetPrices | 0x00d0aa70 | 0x00d0aab0 | equivalent | src/game/SPGonzago/SPCommunityEditor.cpp:5277 |

**Offer to buy a city, with a money check**

- What the game does: OfferToBuyCityOrder_Activate and _Tick run a vehicle that offers to buy a city. The order checks the path and the cost, and ends with '(39a) BC: not enough money' or '(40a) BC: normal completion', plus failure strings for path, move and unknown exits.
- What a mod could do: Change the cost of buying a city, add money checks, or react when a purchase finishes.
- Luau API suggested: `ribosome.on('city.purchaseOffer', fn(vehicle, city, cost))`
- Access: hook. Value: medium. Difficulty: hard.
- Data: Messages (36) BC path failure, (37) BC move failure, (38) bad mineral, (39a/39b) not enough money, (40a/40b) normal completion, (41) unknown exit
- Trust: verified in code (functions read). The cost itself is not traced in this batch. Code reading only; not tried in game.
- Review note: Read OfferToBuyCityOrder_Tick: path failure '(36)', move failure '(37)', money check '(39a)' use civNoun->Fbf0640() as cost vs GetMoney(). Cost itself comes from a civ function not traced.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::VehicleTree::OfferToBuyCityOrder_Tick | 0x00dca7b0 | 0x00dca740 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3800 |
| SP::VehicleTree::OfferToBuyCityOrder_Activate | 0x00dcce90 | 0x00dcce20 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4213 |

**Commodity nodes: mines, capture and conversion**

- What the game does: Commodity nodes (resource sites) have resource points and a max, a hit sphere, a mine state with a timer and a timeout, and the political IDs for construction, capture, conversion and buying, each with a percent. Construction vehicle is tracked too.
- What a mod could do: Read or set a node's resource points; start or stop a mine; set who owns or is capturing a node; change the capture, conversion or buy percent.
- Luau API suggested: `game.commodity.resources(id); game.commodity.setOwner(id, politicalId); game.commodity.setCapturePercent(id, p)`
- Access: read-field, write-field. Value: medium. Difficulty: medium.
- Data: Fields: mResourcePoints (0x1d0), mMaxResourcePoints (0x1d4), mpHitSphere (0x1d8), mbMineInitialized (0x1e4), mMineState (0x1ec), mMineStateTimer (0x1f0), mMineStateTimeout (0x210), mConstructingPoliticalID (0x214), mCapturePoliticalID (0x218), mConvertPoliticalID (0x21c), mBuyPoliticalID (0x220), mCapturePercent (0x224), mConvertPercent (0x228), mBuyPercent (0x22c), mConstructingVehicle (0x1e0).
- Trust: verified in code (functions read). Only the attribute table was read, which gives field names and offsets (+0x1d0 etc., these are the serialized offsets, believable). No logic for mines, capture or conversion is in this function. Not tried in game.
- Review note: 013329c0 is InitCommodityNodeAttributes: a registration of attribute names, ids and offsets (attribute table, usable for save/XML layout), not mine logic. Read the table; offsets and names match the finding. Mine-state meaning was not traced and nothing here shows how to start or stop a mine.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E225 | 0x013329c0 | 0x013329c0 | equivalent | src/game/SPGonzago/SPCommodityNode.cpp:280 |

**City income with a timed boost and a penalty**

- What the game does: cCity::GetFinalIncome returns the base income (i678). Outside space mode, it doubles the result while a boost flag (b698) is set and the city timer value f304 is above a global threshold, and halves it when a penalty flag (b6c0) is set and that threshold is above f304. A companion function clears the boost flag once its timer (mTimer6a0) passes 60000 ms.
- What a mod could do: Read the effective income of any city, or set the boost and penalty flags to make a city pay more or less. A mod could show income in a HUD or grant a temporary bonus after an event.
- Luau API suggested: `game.city(id).income() ; game.city(id).setIncomeBoost(seconds)`
- Access: read-field, write-field, call. Value: medium. Difficulty: medium.
- Data: Fields: i678 base income, b698 boost flag, b6c0 penalty flag, f304 city timer value, g_13f1cac threshold, mTimer6a0 (60000 ms expiry).
- Trust: verified in code (functions read). Meaning of f304 and the global threshold is inferred. The expiry function has no name in the batch. Read from code only; not tried in game.
- Review note: GetFinalIncome matches exactly (outside space mode: x2 when boost flag set and f304 above a global, /2 when penalty flag set and global above f304). The companion clears the boost after 60000 ms or when other conditions hold, and has a second branch (10000 ms) not mentioned.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::GetFinalIncome | 0x00bd8b80 | 0x00bd8cd0 | exact | src/game/SPGonzago/SPCity.cpp:5703 |
| cCity::expire income boost (FUN_00bd8bd0) | 0x00bd8bd0 | 0x00bd8d20 | equivalent | src/game/SPGonzago/SPCity.cpp:5719 |

**Trade partner checks between cities and empires**

- What the game does: HasTradePartnerCiv reports whether a city has a trade partner for a given civ/noun id. FindTradePartnerCity returns the matching partner city. The dev name table calls the first function HasTradeRouteFrom.
- What a mod could do: Ask whether two cities or civs trade, or find a trade partner. Useful for missions or AI that depend on trade.
- Luau API suggested: `game.city(id).tradePartner(nounId)`
- Access: call. Value: medium. Difficulty: easy.
- Data: Argument: nounID (int32).
- Trust: verified in code (functions read). The TSV dev name and the source function name differ for 00bdb200; the source name is shown here. Read from code only; not tried in game.
- Review note: HasTradePartnerCiv and FindTradePartnerCity read: partners are 12-byte entries and the political id is compared; FindTradePartnerCity returns the closest partner.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::HasTradeRouteFrom | 0x00bdb200 | 0x00bdb350 | exact | src/game/SPGonzago/SPCity.cpp:6680 |
| cCity::FindTradePartnerCity | 0x00bdb280 | 0x00bdb3d0 | equivalent | src/game/SPGonzago/SPCity.cpp:6698 |

**Tribute price for a city**

- What the game does: Computes what a civ is asked to pay to get a city's tribute. Base is (owner civ's city count + 2) x 800. It adds a bonus by attitude tier (0 to 1600 in steps of 400), +1600 if the owner is not at war with the first city of the civ, and a bonus from the two civs' government types (a 3x3 table of 0 to 1600).
- What a mod could do: Show or change the tribute price a city charges; build a mod that makes tribute cheaper or dearer by changing the returned amount; explain the price to the player in UI text.
- Luau API suggested: `game.civ.tributePrice(civId, cityId) read; hook on the tribute price function to override its result`
- Access: hook, call. Value: medium. Difficulty: medium.
- Data: Attitude via RelationshipManager GetAttitude(civ politicalID, owner politicalID, 1), tiers 0-4. Government type via civ FUN_00bf0f40 (values 0-2). Constants are hard-coded in the function, not read from tuning.
- Trust: verified in code (functions read). The 0 to 2 value is the civ type from FUN_00bf0f40 (unnamed), not necessarily 'government'. Constants are literals in the function. Tuned gift and the war payment use the same mAmounts[0], so writing it after the lookup is an easy override. Not tried in game.
- Review note: Read GetTributeAmount (dev name FindTargetPrice): base (owner city count + 2) * 800 (0x320), attitude tiers +0/400/800/1200/1600, +1600 when the owner is not at war with the asking civ's first city, plus a 3x3 table (0, 800, 1600) by the two civs' FUN_00bf0f40 value. Matches. Direction: 'civ' is the paying civ (player side), 'ownerCiv' the city's civ. The result is stored into mAmounts[0] by action 0x18646f36, which later actions read as their price.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::FindTargetPrice | 0x00cfe820 | 0x00cfe980 | exact | src/game/SPGonzago/SPCivComm.cpp:344 |

### Tuning tables and formulas

The city game reads its numbers from property groups and formula files. Changing them changes the game without touching code paths.

**City game tuning values from a property group (about 150 named numbers)**

- What the game does: cCityGameTuning::Init looks up property group 0xb6a5c63d and copies roughly 150 values into city-game fields: initial wealth, creatures, tribes and creatures per tribe; relationship effects for gifts, recruits, raids, trades, civ attacks and failed missions; gift and bribe costs; party duration, supplies and happiness bonus; protest, lurk, wander and idle timers and group angles; minimum distance between cities and tribes; road cost, width, refund and speed multiplier; wall segment settings; harvest load limits; military and cultural spawn probabilities; seconds until next city (early and late); conversion and crowd-combat parameters; decay periods for relationships. Values are read with typed helpers (float, int, unsigned, vector3, key instance).
- What a mod could do: Change how many starting tribes and creatures a city game begins with, how fast relationships move, what gifts cost, how long protests last, how often new cities appear, road cost and wall density, or harvest limits, without touching the binary. A mod could read these at load and rewrite the property list before cCityGameTuning::Init runs, or re-run Init after changing values.
- Luau API suggested: `game.tuning.get('city.initialTribes') / game.tuning.set('city.initialTribes', 6) applied before the city game starts; or ribosome.on('city.tuningLoaded', fn)`
- Access: tuning, write-field. Value: high. Difficulty: medium.
- Data: Property group 0xb6a5c63d. Examples of property IDs: 0x1abc7ea kInitialWealth (int), 0x1abc7ec kInitialCreatures (int), 0x1abc7ee kInitialTribes (int), 0x1abc832 kVehicleTradeRelationshipEffect (float), 0x1abc833 kVehicleGiftCost (float), 0x1abc803 kPartySupplyTime (float), 0x4cda099/0x4cda09a kSecondsNextCityEarly/Late (float), 0x4cdad7d kEarlyLateCityThreshold (float), 0x2cb589b kWallBuildingBuffer (int), 0x51c61a5 kRelationshipSpaceDecayPeriod (uint). Full list is in the source.
- Trust: verified in code (functions read). Property IDs are hashed; the names are the developers' names from source comments. Values are read once inside Init, so a write must happen before Init or Init must be re-run. Read from code only; not tried in game.
- Review note: Read the start of Init: property list 0xb6a5c63d; values like kCityHallMoney, kMaxCityUpgradeLevel, kLurkDuration with *1000 scaling for times. The count (about 150) was not counted.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityGameTuning::Init | 0x00cef050 | 0x00cef1b0 | equivalent | src/game/SPGonzago/SPCityGameTuning.cpp:269 |

**Per-building-type tuning: cost, capacity, stay times, money, names**

- What the game does: cBuildingTuning::SetValues reads property group 0xb7e0ff19 for each city building type: House (sleep), entertainment, culture, industry, farm/food, diplomatic, market, military, defense, mission. Per type it reads cost, space cost, capacity, rooms per building, min and max stay (seconds, converted to ms), money deltas per city and per civ, money time, and bundle capacities for the market. Display names are set from literals ("House", "That's Entertainment!", "Culture", "Factory", "Farm", "Diplomacy Building", "Military Base", "Defense", "Mission"). Also reads the building pad border size and civic object cost.
- What a mod could do: Change what a house, factory, farm or market costs, how many people it holds, how long a citizen stays, or how much money it makes, or rename building types. A mod could read the struct after SetValues, or rewrite the property list before it runs.
- Luau API suggested: `game.tuning.building('House').cost = 200 or game.tuning.get('building.house.capacity')`
- Access: tuning, read-field, write-field. Value: high. Difficulty: medium.
- Data: Property group 0xb7e0ff19. Examples: 0x15a4cb4 kSleepEnergyDelta (float), 0x15a4cc9 kSleepCost (float), 0x15a4cd6 kSleepCapacity (int), 0x15a4cfa kRoomsPerHouse (int), 0x15a4cde kSleepMinStay (float, x1000), 0x1a821c5 kEntertainmentDelta, 0x15a4d88 kCultureCost, 0x1ba5251 kDefenseCost, 0x282ce9c kBuildingPadBorderSize. Strings listed in summary.
- Trust: verified in code (functions read). Values are stored in a struct whose global instance is not named in this file; the instance address is not shown here, so finding it needs a check in the binary. Read from code only; not tried in game.
- Review note: Read SetValues: property list 0xb7e0ff19, F()/I() macros read floats/ints into globals; stay times multiplied by 1000; names via SETSTR. Matches the finding. Global addresses not shown here.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cBuildingTuning::SetValues | 0x00cecf10 | 0x00ced070 | equivalent | src/game/SPGonzago/SPCityGameBuildingTuning.cpp:113 |

**Civ-mode tuning overrides (entertainment threshold, protest duration)**

- What the game does: cCityGameTuning::SwitchToCivMode reads property group 0xb6a5c63d again and overwrites the entertainment threshold and protest duration for civ mode from properties 0x1ac13b9 and 0x1ac13ba.
- What a mod could do: Give civ mode different protest and entertainment thresholds from city mode. A mod could hook the switch and change these two values.
- Luau API suggested: `ribosome.hook(0x00cf0cf0, fn) or game.tuning.set('civ.protestDuration', v)`
- Access: tuning, hook, write-field. Value: low. Difficulty: easy.
- Data: Property group 0xb6a5c63d; properties 0x1ac13b9 (float, mEntertainmentThreshold), 0x1ac13ba (float, mProtestDuration).
- Trust: verified in code (functions read). Only two values seen in this function. Read from code only; not tried in game.
- Review note: Read FUN_00cf0cf0: re-reads three floats (0x1ac13b9..0x1ac13bb) from the same list 0xb6a5c63d into mEntertainmentThreshold, mProtestDuration, mLurkDuration (note: it sets the lurk duration, not only protest and entertainment).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityGameTuning::SwitchToCivMode | 0x00cf0cf0 | 0x00cf0e50 | exact | src/game/SPGonzago/SPCityGameTuning.cpp:438 |

**City game formulas loaded from ArithmeticaFile hashes**

- What the game does: nCityGameFormulas::LoadFormulas loads twelve formula files by hash into fixed 0x98-byte buffers: tribe chance to recruit, player recruit success, tribe chance to raid, player raid success, tribe food, recruit from tribe, attack chance to die, tribe attack when approached, lurk, raid farm, vehicle stats, and wander. A thirteenth anonymous formula goes into g_169c9c8.
- What a mod could do: Replace or tune the odds of tribes recruiting or raiding, how dangerous attacks are, how vehicles scale, how far tribes wander. A mod could hook LoadFormulas and load its own formula file into the same buffers, or evaluate the buffers with the formula engine to read current odds.
- Luau API suggested: `ribosome.hook(0x00ceec60, fn) to swap a formula file, or game.formulas.load('tribeChanceToRaid', path)`
- Access: hook, read-field, write-field. Value: high. Difficulty: hard.
- Data: Hashes passed to LoadArithmeticaFile: 0x76a22983 tribe recruit chance, 0xacb97b49 player recruit success, 0x58eee579 tribe raid chance, 0xe0fc6df9 player raid success, 0x12a50d5f tribe food, 0x3d7b29fa recruit from tribe, 0xdbe48be7 attack chance to die, 0x027b0c3c tribe attack when approached, 0xdb334a60 lurk, 0x2278cc41 raid farm, 0xe86722a6 vehicle stats, 0xfe791351 wander, 0xb3a05c62 anonymous. Buffers: gTribeChanceToRecruit, gChancePlayerRecruitSuccessful, etc. (SP::nCityGameFormulas).
- Trust: verified in code (functions read). The ArithmeticaFile format and the formula engine are not in this batch; the buffer contents are opaque here. Which formula drives which game decision is inferred from the names. Read from code only; not tried in game.
- Review note: Read LoadFormulas: 13 calls to LoadArithmeticaFile_007f2240(hash, 0, buffer) with the listed hashes; the sizes (0x98) and the names of the formulas come from the buffer global names. Meaning of each formula is inferred from names. Overriding by hooking the loader to redirect hashes is simpler than replacing buffers.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::nCityGameFormulas::LoadFormulas | 0x00ceec60 | 0x00ceedc0 | exact | src/game/SPGonzago/SPCityGameFormulas.cpp:32 |

**City territory radius**

- What the game does: UpdateRadius reads the territory radius from the colony tuning object (GetTerritoryRadius) and passes it to the territory's virtual radius setter. Overlaps(other) tests whether the distance between the two territory centres is below the other territory's radius plus a margin field (m10c). SetRadius takes no argument and calls a model-world virtual with (0, 2). SetPoliticalID forwards the id to the spatial sub-object.
- What a mod could do: Change how far a city's territory reaches (through the colony tuning value, or by hooking UpdateRadius); test whether two territories overlap.
- Luau API suggested: `game.territory.radius(cityId) read; game.territory.overlaps(cityA, cityB)`
- Access: tuning, call, read-field. Value: medium. Difficulty: easy.
- Data: Colony tuning via FUN_01029790 (GetTerritoryRadius); territory margin field m10c; spatial sub-object at +0x34.
- Trust: verified in code (functions read). Overlaps uses one radius, not both. SetRadius does not take a radius. The tuning key was not named. m10c is a header name. Not tried in game.
- Review note: Read all four. UpdateRadius reads GetTerritoryRadius from the ColonyTuning singleton and calls a virtual setter (vtable +0x60). Overlaps: distance between the two spatial centres < OTHER territory's radius (os->v70()) + m10c, NOT the sum of both radii. SetRadius takes no argument: it calls vtable +0x18 on the Gonzago model world with (0,2), so it does not 'set' a given radius. SetPoliticalID forwards to the sub-object's setter.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCityTerritory::UpdateRadius | 0x00beba70 | 0x00bebbc0 | exact | src/game/SPGonzago/SPCityTerritory.cpp:219 |
| cCityTerritory::Overlaps | 0x00bebc10 | 0x00bebd60 | exact | src/game/SPGonzago/SPCityTerritory.cpp:258 |
| cCityTerritory::SetRadius | 0x00bebd90 | 0x00bebee0 | exact | src/game/SPGonzago/SPCityTerritory.cpp:292 |
| cCityTerritory::SetPoliticalID | 0x00bebd70 | 0x00bebec0 | exact | src/game/SPGonzago/SPCityTerritory.cpp:285 |

**City attributes and city appearance schedule**

- What the game does: The city simulator stores per-city attributes: ID for the city marker, position, orientation, continent, player-city and neutral flags, coastal flag, personality, appearance order, wall offset, tribe, political ID, colour ID and wall prop key. Global data holds the city appearance timer, total cities, cities not yet appeared, and the appearance list. CVG_PRE_NewCityAppears uses this schedule.
- What a mod could do: Read which cities exist and whether they have appeared; make a city appear early; change a city's personality or political owner; add a new city to the appearance list.
- Luau API suggested: `game.cities.list() read; game.cities.setOwner(cityId, politicalId); game.cities.forceAppear(cityId)`
- Access: read-field, write-field, event. Value: medium. Difficulty: medium.
- Data: Per-city names: miMarkerID, mPosition, mOrientation, miContinent, mbIsPlayerCity, mbIsNeutral, mbIsCoastalCity, miPersonality, miAppearanceOrder, mbHasAppeared, mpTribe, mPoliticalID, miCivColorID, mWallOffset, mWallPropKey. Global names: mTimer, mCityAppearanceTimer, mNumCitiesTotal, mNumCitiesNotAppearedYet, mCityAppearanceInfo.
- Trust: verified in code (functions read). Only the attribute table (names/offsets for serialisation) was read; no schedule logic is shown. The functions that run the schedule were not checked. Not tried in game.
- Review note: 01313ff0 is InitCityAttributes: an attribute table of field names, ids and offsets (miMarkerID +0, mPosition +4, mOrientation +0x10, ... mWallPropKey +0x48). The name list is correct (it also has mbIsPlayerContinent, omitted). No code about the appearance schedule was read, so 'city appearance schedule' claims are name-only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E231 | 0x01313ff0 | 0x01313ff0 | exact | src/game/SPGonzago/SPCitySimulator.cpp:322 |
| $E235 | 0x01314630 | 0x01314630 | exact | src/game/SPGonzago/SPCitySimulator.cpp:386 |

**City count scale**

- What the game does: PlayerCityCountRatio reads the player's city count and writes it into the SimSingleton's city-count scale field (offset 0xac), which the simulator uses as a ratio. The seed helper also loads a fixed resource ID list and two counts for mode 1.
- What a mod could do: Read the scale the simulator uses for city count; change it to tune how fast the simulator reacts to city count.
- Luau API suggested: `game.sim.cityCountScale() read`
- Access: read-field, write-field. Value: low. Difficulty: medium.
- Data: SimSingleton (size 0xc8) mCityCountScale at +0xac; SimSingleton singleton at 0x0167a60c.
- Trust: not checked against the source. What the simulator does with the scale was not traced. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::PlayerCityCountRatio | 0x00cf8e20 | 0x00cf8f80 | exact | match/slices/s00cf8e20/s00cf8e20.cpp |
| cStageIDs::SeedIDs | 0x00cf9190 | 0x00cf92f0 | exact | match/slices/s00cf9190/s00cf9190.cpp |

**Civilization save layout and tuning table**

- What the game does: cCivilization has a 57-entry attribute table (cCivilization_sAttributes) and a Write function. The table documents what is saved per civ (money, levels, flags and so on).
- What a mod could do: Read civ save data from a mod; add mod fields in the same serializer style.
- Luau API suggested: `not needed; a save API would expose civ fields`
- Access: read-field. Value: low. Difficulty: hard.
- Data: cCivilization_sAttributes table of 57 entries of 0x3c bytes.
- Trust: not checked against the source. Field list was not fully read. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivilization::Write | 0x00bf0e00 | 0x00bf0f40 | exact | src/game/SPGonzago/SPCivilization.cpp:1138 |
| $E406 | 0x0132ffd0 | 0x0132ffd0 | exact | src/game/SPGonzago/SPCivilization.cpp:1749 |

### Stage events, transitions and progression

Entering and leaving the civilization stage, civ level, capture counters, tutorial flags and unlock gates.

**City-stage message and transition events**

- What the game does: The city stage's HandleMessage reacts to named transitions by their ID: TRG2CVG_CivStart (enter the civ stage), CVG_SendVehicleToCommodity, CVG_PRE_NewCityAppears (a new city is about to appear; it checks a config and tools), CVG_Capture (may start the tech hint or unlock the sea vehicles), CVG_UnlockSea, CVG_UnlockUFO (camera move), CVG_Lose. Other messages are numeric IDs (for example editor exit, simulation update, UI tooltip).
- What a mod could do: Hook these stage events to run mod logic when the civ stage starts, when a city appears, when the player captures a city, or when the game is lost. Post the same transition names to trigger the game's own reactions.
- Luau API suggested: `ribosome.on('civ.stageStart', fn); ribosome.on('civ.cityAppears', fn); ribosome.on('civ.capture', fn); ribosome.on('civ.lose', fn)`
- Access: message, event. Value: high. Difficulty: easy.
- Data: Transition names: TRG2CVG_CivStart, CVG_SendVehicleToCommodity, CVG_PRE_NewCityAppears, CVG_Capture, CVG_UnlockSea, CVG_UnlockUFO, CVG_Lose. Numeric message IDs registered in Init include 0x1a0219e, 0x164b4eb, 0x44f1189, 0x30c11c7, 0x5356bb5, 0x56cfe69, 0x5dbc31e, 0x5dfb3c8, 0x5dfb77f, 0x5dfb782, 0x5dfb786, 0x5f4d02a, 0x604bf01, 0x5668f43, 0x5badd9f, 0x5bff9c8, 0xb2699149, 0x66e0e11, 0x670eccd, 0x679c40d (IDs are hashes; the mapping is partly guessed from handler behaviour).
- Trust: verified in code (functions read). Transition names are strings; the numeric ids are hashes. CVG_Capture is also posted as CVG_Capture_Nuked. Init was not read. Not tried in game.
- Review note: Read HandleMessage. TRG2CVG_CivStart (message 0x44f1189), CVG_SendVehicleToCommodity, CVG_PRE_NewCityAppears (config 0x4ea96cb and tools), CVG_Capture/CVG_Capture_Nuked, CVG_UnlockSea/CVG_UnlockAir, CVG_UnlockUFO, CVG_Lose are real transition names handled in the message 0x44f1189 branch. CVG_Lose is also posted from message 0x164b4eb when the player has no tribes. Messages are routed by hash id, and a script can listen to messages natively. Init (00cf7dc0) was not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCivModeStrategy::HandleMessage | 0x00cfd3a0 | 0x00cfd500 | equivalent | src/game/SPGonzago/SPCityModeStrategy.cpp:2642 |
| SP::cCivModeStrategy::Init | 0x00cf7dc0 | 0x00cf7f20 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1654 |

**City-stage entry, exit and mode transition hooks (Ribosome already has this in part: app mode and stage change events)**

- What the game does: InitCityCivModeFromLaunchScreen sets up the civ stage when launched from the launch screen. PreGameModeTransition runs before a mode change: it resets effects, refreshes tooltips and, when entering one mode, shows day stats. PostGameModeTransition runs after. SignalCivEvent and FinishMaxLoad handle the end of a load.
- What a mod could do: Run mod setup on entering the civ stage; run mod teardown on leaving it; react to specific mode changes.
- Luau API suggested: `ribosome.on('civ.enter', fn); ribosome.on('civ.exit', fn)`
- Access: event, hook. Value: low. Difficulty: easy.
- Data: Mode IDs compared as hashes (for example 0x01654c08, 0x01654c06, 0x00dbdba1, 0x01654c04). Effects manager call 0xb.
- Trust: verified in code (functions read). Two of four listed functions are empty and removed. Mode ids are hashes (0x01654c04 is civ mode). App mode events already cover entering and leaving. Not tried in game.
- Review note: 00cfe5b0 (PostGameModeTransition) is an empty function in the source and 00cfb660 (FinishMaxLoad) is an empty stub, so both are removed from the list. InitCityCivModeFromLaunchScreen (00cfa410) sets camera/planet state and posts a message, not obviously 'from launch screen'. PreGameModeTransition (00cfa610) is read: compares to the strategy's current mode, resets effects when leaving mode 0x01654c04, refreshes tooltips, and shows day stats when entering 0x01654c08. Ribosome already has app mode change events, so the extra value is small.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCivModeStrategy::InitCityCivModeFromLaunchScreen | 0x00cfa410 | 0x00cfa570 | equivalent | src/game/SPGonzago/SPCityModeStrategy.cpp:2272 |
| SP::cCivModeStrategy::PreGameModeTransition | 0x00cfa610 | 0x00cfa770 | equivalent | src/game/SPGonzago/SPCityModeStrategy.cpp:2338 |

**Transition from city stage to space stage**

- What the game does: TransitionToSpaceMode sets the space app mode's position vector to the selected point, runs the rollover exit, unpauses or pauses through the game time pause gates, marks the active camera, counts empty buildings in each city, updates a sim value and sets the pollinator property for the player's species animated creature.
- What a mod could do: Trigger the civ-to-space transition from a mod; react to it by hooking the transition function.
- Luau API suggested: `game.stage.toSpace(x, y, z); ribosome.on('civ.toSpace', fn)`
- Access: call, hook. Value: medium. Difficulty: medium.
- Data: Pause gate IDs 0x4bf38a6, 0x4bf38a8; sim call with 10 and the selection point; pollinator property 0x3d1afc95 set to the species animated creature key.
- Trust: verified in code (functions read). The source line is from the batch table and may point at a nearby line. Not tested in game.
- Review note: Matches: sets AppModeSpace()->mVec to the position, pause gate handling, flags the camera and loops over cities calling CountEmptyBuildings.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityInputStrategy::TransitionToSpaceMode | 0x00cf44c0 | 0x00cf4620 | equivalent | src/game/SPGonzago/SPCityInputStrategy.cpp:2495 |

**One-time event when a civ has enough vehicles**

- What the game does: OnVehicleCreated runs when the player buys a vehicle. It counts the civ's vehicles, compares to a threshold that depends on the difficulty level, raises a one-time civ event flag the first time the count passes it, and sends a telemetry item.
- What a mod could do: React to the player's fleet size; change the threshold per difficulty; log vehicle purchases.
- Luau API suggested: `ribosome.on('civ.vehicleThreshold', fn) using the OnVehicleCreated hook`
- Access: event, hook. Value: medium. Difficulty: easy.
- Data: cPlayer GetDifficultyLevel (0x00c75420); one-time event key hash 0x00c78420 call AddOneTimeEventFlag; telemetry item.
- Trust: not checked against the source. Threshold values are not in this slice (they come from difficulty). Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivModeStrategy::OnVehicleCreated | 0x00cf8ec0 | 0x00cf9020 | exact | match/slices/s00cf8ec0/s00cf8ec0.cpp |

**Capture counters and the tech-path choice**

- What the game does: A civ counts three kinds of captures: military, religious and economic. FUN_00bf1880 returns each kind's share of the largest count (0 when none). OnTechLevelUpgradeButtonPress reads the three shares and picks the path with the highest share, then sets the terrain sphere's chosen path and plays the matching effect.
- What a mod could do: Read which victory path a civ is leaning toward; force a path choice; react when a civ upgrades its tech level.
- Luau API suggested: `game.civ.captureShare(civId, 'military') read; ribosome.on('civ.techUpgrade', fn)`
- Access: read-field, call, event. Value: medium. Difficulty: medium.
- Data: Counters mMilitaryCaptureCount, mReligiousCaptureCount, mEconomicCaptureCount. Path keys: 0x0a35d0f5 (military), 0x3360727f (economic), 0x6aeb96a1 (religious); FUN_00bf01f0(kind, 0) gives the counts. Terrain sphere field miField_1108 stores the chosen path. Effect hash 0x99f0d1da.
- Trust: verified in code (functions read). The key-to-path mapping was taken from the code's branch shape and should be double-checked. Not tested in game.
- Review note: Matches: capture counts for military/religious/economic; FUN_00bf1880 returns count/max for hashes 0xa35d0f5, 0x3360727f, 0x6aeb96a1 (share of the largest count); OnTechLevelUpgradeButtonPress picks the largest.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivilization::FUN_00bf1880 (capture share) | 0x00bf1880 | 0x00bf19c0 | equivalent | src/game/SPGonzago/SPCivilization.cpp:1380 |
| SP::cCivModeStrategy::OnTechLevelUpgradeButtonPress | 0x00cf8160 | 0x00cf82c0 | equivalent | src/game/SPGonzago/SPCityModeStrategy.cpp:1700 |

**Civ level and state machine**

- What the game does: RaiseLevel only moves a civ up (never down). When the player's civ reaches level 4 it calls the city-stage DoNext step with a hashed tutorial/stage ID. Each civ has a state value (a 'state' field with an ID); SetState only accepts state 1 or 2 for its own ID, and IsBelowTopState is true while state is 4 or lower. The city-stage mode checks events after a level change.
- What a mod could do: Force a civ to a level, trigger the next civ step at level 4, or read whether a civ is still in its early states.
- Luau API suggested: `game.civ.setLevel(civId, n); game.civ.level(civId) read`
- Access: call, read-field, write-field. Value: medium. Difficulty: medium.
- Data: Fields mLevel, mState434, mId438. Hash 0x3120767d is the DoNext step invoked at level 4 for the player.
- Trust: verified in code (functions read). Level meanings (what each level unlocks) were not traced. Calling RaiseLevel fires the same checks the game does, which a mod should expect. Not tested in game.
- Review note: RaiseLevel (never lowers; level >= 4 on player calls DoNext(0x3120767d,1); also calls CheckEvents for the player), SetState (id must equal mId438, state must be 1 or 2) and IsBelowTopState (state <= 4) read: matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivilization::RaiseLevel | 0x00bef770 | 0x00bef8c0 | exact | src/game/SPGonzago/SPCivilization.cpp:967 |
| cCivilization::SetState | 0x00bef800 | 0x00bef950 | exact | src/game/SPGonzago/SPCivilization.cpp:990 |
| cCivilization::IsBelowTopState | 0x00bef7e0 | 0x00bef930 | exact | src/game/SPGonzago/SPCivilization.cpp:982 |

**Civ tutorial flags and civ-event signalling**

- What the game does: Civ events are stored as one-time flags by hash (MarkCivEventAsOccurred, HasCivTutorialOccurred). SignalCivEvent is called on mouse wheel style input and advances the tutorial when a flag is set and the stage is in civ mode: it removes a UI hint, releases a pause gate, marks the second tutorial event, and re-checks events. DoNextCivTutorial advances the tutorial sequence.
- What a mod could do: Set or read tutorial progress, skip or replay a tutorial step, or pause/unpause the game when a tutorial step fires.
- Luau API suggested: `game.civ.tutorialDone(id) read; game.civ.markTutorial(id); ribosome.on('civ.tutorialStep', fn)`
- Access: read-field, write-field, call. Value: medium. Difficulty: easy.
- Data: Event request struct: id, pad, hash 0xaa9a8ed7. Tutorial IDs 0x64e6674, 0x64e6676 (civ tutorial). Hint IDs 0x5f011813, 0xdb5f195a, 0x90382acc (UI hints).
- Trust: verified in code (functions read). Stored in the terrain sphere's event list (via the sphere's vtable), so the storage detail is partly guessed. Not tested in game.
- Review note: MarkCivEventAsOccurred and HasCivTutorialOccurred read: they store/test a flag on the terrain sphere using hash 0xaa9a8ed7. Claims about SignalCivEvent not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::`anonymous namespace'::MarkCivEventAsOccurred | 0x00cf77f0 | 0x00cf7950 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1461 |
| SP::cCivModeStrategy::HasCivTutorialOccurred | 0x00cf7830 | 0x00cf7990 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1474 |
| SP::cCivModeStrategy::DoNextCivTutorial | 0x00cfa990 | 0x00cfaaf0 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:2454 |
| SP::cCivModeStrategy::SignalCivEvent | 0x00cfab90 | 0x00cfacf0 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:2535 |

**Vehicle build gates by civ tech level**

- What the game does: CanBuildSeaVehicles is true when the player civ's level field (+0x298) is 4 or more; CanBuildAirVehicles when it is 3 or more. FirstPlayerLandVehicle (dev name) returns the first buildable vehicle in the civ's list that is not flagged and that matches a kind check.
- What a mod could do: Unlock sea or air vehicles for a mod without changing the level; query what the player can build; choose which vehicle a mod spawns.
- Luau API suggested: `game.civ.canBuild('sea') read; ribosome.on('civ.canBuildSea', fn) hook to return true`
- Access: read-field, hook, call. Value: medium. Difficulty: easy.
- Data: Level value at civ offset 0x298; vehicle list at civ offset 0xb0; vehicle flag at element offset 0xb1c; kind check through a sub-object virtual slot.
- Trust: verified in code (functions read). The offset meanings come from the code shape; the level semantics are not named. Not tested in game.
- Review note: Matches: sea vehicles at level >= 4, air at level >= 3, both reading civ +0x298 as a raw offset in the body (probably mLevel; offset not cross-checked with RaiseLevel). FirstPlayerLandVehicle not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCivModeStrategy::CanBuildSeaVehicles | 0x00cf75d0 | 0x00cf7730 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1365 |
| SP::cCivModeStrategy::CanBuildAirVehicles | 0x00cf7600 | 0x00cf7760 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1375 |
| SP::cCivModeStrategy::FirstPlayerLandVehicle | 0x00cf7d40 | 0x00cf7ea0 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1630 |

**City-stage achievement awards**

- What the game does: DoCVGCompletionAchievements runs at the end of the civ stage. It sets achievement progress from the player civ's capture counts (three counts), awards an achievement when the terrain sphere's size value is below a threshold, one when a hashed check on the sphere passes, and one when a sphere state equals 2.
- What a mod could do: Award the same achievements from a mod, or add a mod achievement that uses the same counts.
- Luau API suggested: `game.achievements.award(name) (name mapped from the hash)`
- Access: call, event. Value: medium. Difficulty: easy.
- Data: Achievement hashes 0x256ed7f6, 0x78d05a36, 0xc15fda9b, 0xb2352dc5 (progress), 0x6a5c80e9, 0x9d649052, 0xa7b1c920 (awards). Sphere size threshold 0x36ee80 at sphere offset 0x128c.
- Trust: verified in code (functions read). Achievement names are hashes; mapping them to names was not done. Not tested in game.
- Review note: DoCVGCompletionAchievements read: three capture counts to auto-test achievements, plus three conditional awards (terrain sphere +0x128c < 0x36ee80, a hashed check, a state == 2). Matches. The +0x128c offset is raw in the body.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCivModeStrategy::DoCVGCompletionAchievements | 0x00cf7630 | 0x00cf7790 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1385 |

**Camera jump to a city by number**

- What the game does: CameraGoToCity takes a city number. Number 1 is the player's own city (from the noun manager); other numbers index the civ-mode city list (GetNumberedCity(n-1)). It asks the city for a camera target and moves the active game camera there.
- What a mod could do: Move the camera to a chosen city from a mod (for example a tour of cities, or to show a new city when it appears).
- Luau API suggested: `game.camera.goToCity(n)`
- Access: call. Value: medium. Difficulty: easy.
- Data: City camera target at city offset 0x120, call slot 0x2c; camera move through the camera's vtable slot.
- Trust: verified in code (functions read). Number 0 meaning is not traced. Not tested in game.
- Review note: Matches: number 1 gives the player's city, others GetNumberedCity(n-1), then moves the active camera.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityInputStrategy::CameraGoToCity | 0x00cf1000 | 0x00cf1160 | exact | src/game/SPGonzago/SPCityInputStrategy.cpp:1091 |
| SP::cCivModeStrategy::GetNumberedCity | 0x00cfb610 | 0x00cfb770 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:2623 |

**Tool modes and weapon mode**

- What the game does: EnterWeaponMode switches the civ input to a tool mode (values 2, 5 and 8 are handled) when the player's civ allows that tool mode, then sets the editor cursor for that mode.
- What a mod could do: Switch the player into a weapon or tool mode from a mod; check whether a tool mode is allowed for the civ.
- Luau API suggested: `game.civ.setToolMode(mode) with a permission check`
- Access: call. Value: medium. Difficulty: medium.
- Data: Tool mode IDs 2, 5, 8; civ check via a civ sub-call with the mode ID; cursor set through the editor cursor table.
- Trust: verified in code (functions read). The meanings of modes 2, 5 and 8 are not named. Not tested in game.
- Review note: Matches: tool modes 2, 5 and 8 handled in the switch (the other modes go to a default branch), gated by FUN_00bf8a00. These are the same kind numbers used by GetSuperweaponKind for the civ-level weapon.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityInputStrategy::EnterWeaponMode | 0x00cf1be0 | 0x00cf1d40 | exact | src/game/SPGonzago/SPCityInputStrategy.cpp:1622 |

**City music position**

- What the game does: UpdateCityMusicPosition moves the city music source to the camera-side position (the system position), and only when the civ has cities and a music object.
- What a mod could do: Move or set the city music source; play a mod sound at the city centre.
- Luau API suggested: `game.audio.cityMusicPosition(x, y, z)`
- Access: call. Value: low. Difficulty: easy.
- Data: City music object; system position via a system virtual slot 0x10.
- Trust: not checked against the source. Music identity not traced. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivilization::UpdateCityMusicPosition | 0x00bf0f90 | 0x00bf10d0 | exact | src/game/SPGonzago/SPCivilization.cpp:1186 |

**Tech-upgrade hint**

- What the game does: StartTechHint starts the tech-upgrade hint: it gets the noun manager and message manager, builds a camera message with a distance value and posts it to the camera, and starts the hint sequence.
- What a mod could do: Start the tech hint for a mod-driven moment, or change the camera distance it uses.
- Luau API suggested: `game.hints.startTechHint()`
- Access: call. Value: low. Difficulty: easy.
- Data: Camera message struct with distance at +0x20; message manager; noun manager.
- Trust: not checked against the source. Distance meaning is inferred from the struct layout. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivModeStrategy::StartTechHint | 0x00cf93b0 | 0x00cf9510 | exact | match/slices/s00cf93b0/s00cf93b0.cpp |

**Civ-stage simulator registration**

- What the game does: RegisterSimulators creates the civ stage's simulator singletons (vehicle ticker and sim modes of sizes 0x58, 0xc8 and 0x40) for the current mode, and UnregisterSimulators removes them. NotifyDataDestroyed reacts when game data is destroyed.
- What a mod could do: Add a custom simulator for the civ stage; react to data destruction in the stage.
- Luau API suggested: `ribosome.on('civ.simRegistered', fn)`
- Access: call, event. Value: low. Difficulty: hard.
- Data: Simulator singletons allocated with the SimSingleton tag; the CVG_UnlockUFO trigger is posted through the trigger manager at this point.
- Trust: not checked against the source. Adding a simulator needs engine internals not checked here. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCivModeStrategy::RegisterSimulators | 0x00cf8560 | 0x00cf86c0 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1767 |
| SP::cCivModeStrategy::UnregisterSimulators | 0x00cf86d0 | 0x00cf8830 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1820 |
| SP::cCivModeStrategy::NotifyDataDestroyed | 0x00cf8860 | 0x00cf89c0 | exact | src/game/SPGonzago/SPCityModeStrategy.cpp:1875 |

### Diplomacy, relationships and communication

Trade, gifts, alliances, war and buying cities between civilizations.

**Diplomacy action table (trade, gifts, war, alliance, buy city)**

- What the game does: DoCivCommAction(action, source, city) dispatches on an action hash chosen in the comm UI. Stop/resume trading toggles the player's trade routes. 0x91386d6c: the player pays the tuned amount (mAmounts[0]) to the civ and the civ declares war on the city. 0x9f0ff4cb: the civ pays 2000 to the player to join an alliance against the city. 0xe7977907: the civ pays 4000 to the player to break an alliance. Gifts of 1000/2000/4000 and a tuned gift are paid by the player; the relationship weight is reduced for civs that have an ally (IsAllied: some other civ with attitude 4 toward the player). Buy-city actions (index 0 to 4, price from mAmounts[i]) only grade the offer against the player's city value and record relationship events (under -1 or -3, over +2); no city changes hands there. 0x3ef09234 hands over all of the source civ's cities to the player. FindTargetCity(n, source) returns the nth city not owned by the source civ or the player. Every action records a weighted event with the RelationshipManager (war 1.0, alliance 1.0/2.0/5.0, broke deal 1.0, gift amount/100 or /400, insult 1.0, compliment 1.0, demand rejected 1.0).
- What a mod could do: Hook DoCivCommAction to change prices or refuse a deal, add a new action hash, or trigger a war declaration by posting an action. Change relationship weights.
- Luau API suggested: `game.civ.doAction(actionHash, fromCivId, toCityId); ribosome.on('civ.deal', fn) hook on DoCivCommAction`
- Access: hook, call, message. Value: high. Difficulty: medium.
- Data: Action hashes (for example 0x91386d6c war payment, 0x9f0ff4cb alliance payment, 0xe7977907 break alliance, 0x23a2d684 tuned gift, 0x758330b8 to 0x758330bc buy city 0 to 4, 0x18646f36 set tuned amount). Prices in the civ comm tuning object (g_civCommTuning mAmounts[]). Dialogue replies are hashes (0x1583d650, 0x92c5ebbc, 0xd297847d). Money moves through SpendMoney and ReceiveMoney.
- Trust: verified in code (functions read). Action ids are hashes with no string table; names come from behaviour. Buy-city case 4 falls through into case 0xa3c1d501 in the decompile. Prices are in a global tuning table (g_civCommTuning mAmounts[]), so they can be written without code changes. Not tried in game.
- Review note: Read DoCivCommAction fully. Corrections: (1) war action 0x91386d6c: player pays tuned amount mAmounts[0] to the civ, civ declares war on the city; (2) 0x9f0ff4cb: the OTHER civ pays 2000 to the player (player receives), not the other way round; (3) break alliance 0xe7977907: the other civ pays 4000 to the player, and relations with the city's civ are reset; (4) gifts 4000/2000/1000 are paid by the player, and the relationship weight is divided by 3 (amount/3 then /100) when the recipient has an ally; (5) tuned gift 0x23a2d684 halves for allies; (6) buy-city cases (0x758330b8..bc) do NOT transfer a city: they compare the chosen price to the player's stored city value and record 'bought under/over' relationship events and a reply; (7) 0x18646f36 finds the 7th target city and stores GetTributeAmount in mAmounts[0]. Merged finding 42 (FindTargetCity, IsAllied) and 58 (relationship events recorded).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::DoCivCommAction | 0x00cfeeb0 | 0x00cff010 | equivalent | src/game/SPGonzago/SPCivComm.cpp:593 |
| SP::FindTargetCity | 0x00cfee00 | 0x00cfef60 | exact | src/game/SPGonzago/SPCivComm.cpp:568 |
| SP::HasAllyCiv | 0x00cfe930 | 0x00cfea90 | exact | src/game/SPGonzago/SPCivComm.cpp:387 |
| SP::FindTargetPrice | 0x00cfe820 | 0x00cfe980 | exact | src/game/SPGonzago/SPCivComm.cpp:344 |

**Comm attribute tables**

- What the game does: InitCommAttributes and InitCommEventAttributes build the field tables for communication objects: source (mpSource), target (mpTarget), comm file ID, comm group ID and position. The table shows which fields a comm event carries.
- What a mod could do: Read the fields of a communication event; create a comm event with the same fields from a mod.
- Luau API suggested: `ribosome.on('civComm.opened', fn) (comm file and group IDs)`
- Access: read-field, message. Value: medium. Difficulty: medium.
- Data: Names: mpSource, mpTarget, mCommFileID, mCommGroupID, mPosition; hashes 0x4473680, 0x4473681, 0x4473682, 0x4473683, 0x44dd929.
- Trust: not checked against the source. Comm file contents (the text and tree) are not in this batch. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E236 | 0x01315960 | 0x01315960 | exact | src/game/SPGonzago/SPCommManager.cpp:955 |
| $E240 | 0x01315a50 | 0x01315a50 | exact | src/game/SPGonzago/SPCommManager.cpp:964 |

**Event log items**

- What the game does: cEventLogCommItem is an event log record shown to the player. Its Write (src/game/SPGonzago/SPCivComm.cpp:512) writes it to a save, and Read restores it. The event log holds a list of these items.
- What a mod could do: Read the player's recent event log from a mod; append a log item for a custom event.
- Luau API suggested: `game.eventLog.items() read; game.eventLog.add(item)`
- Access: read-field, write-field. Value: medium. Difficulty: medium.
- Data: Event log item array read through load_ref_array_vcall (match/synth/load_ref_array_vcall.cpp).
- Trust: not checked against the source. Item field layout was not traced. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cEventLogCommItem::Write | 0x00cfeb40 | 0x00cfeca0 | exact | src/game/SPGonzago/SPCivComm.cpp:512 |
| SP::cEventLogCommItem::Read | 0x00cfebb0 | 0x00cfed10 | exact | match/synth/serializable_read_scope_void.cpp |

**Civ communication and relationship panel slots**

- What the game does: The civ screen keeps a small table of civilization buttons (12-byte entries at this+0x8c). ActivateCommRelPanel sets click callbacks on the comm and relationship windows, using the icon index and an offset of 0x323776 for the second callback set. AssignCommRelPanel and AssignFreeCommRelPanel attach a civilization to one of the panels, InitCommRelPanels sets them up, and SetCommScreenVisibility shows or hides a comm screen. OnPlayerCivChanged reads the player civ, calls GameTime, and updates a tooltip when the time value changes. Update runs each frame for the panel set.
- What a mod could do: Show which civilizations have comm panels and which is active. Open a civilization's comm screen from script. Add a custom button or tooltip to the comm panel.
- Luau API suggested: `game.ui.commPanel.open(civId) / game.ui.commPanel.visible() / ribosome.hook('cSPUIGlobalUICiv_s00e0_6220::SetCommScreenVisibility', fn)`
- Access: call, read-field, hook. Value: low. Difficulty: medium.
- Data: Window IDs 0x46977ff and 0x55d626f for the comm and relationship windows. Icon offset 0x323776. Global UI window 0xabcd1001 for tooltip. Global slot memory at 0x015a4880 (cached time id).
- Trust: verified in code (functions read). Read from the decompiled C++ only; not tested in the game. Window IDs and offsets are hard-coded in the decompile. Values in the slot table (this+0x8c) are not explained here.
- Review note: ActivateCommRelPanel and AssignCommRelPanel read; entries at this+0x8c, 12 bytes each, windows 0x46977ff and 0x55d626f; AssignCommRelPanel also refcounts the civ. Rest not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUIGlobalUICiv::ActivateCommRelPanel | 0x00e04770 | 0x00e04740 | complete-not-exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2228 |
| SP::cSPUIGlobalUICiv::AssignCommRelPanel | 0x00e064f0 | 0x00e064d0 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2990 |
| SP::cSPUIGlobalUICiv::AssignCivToCommRelPanel | 0x00e06630 | 0x00e06610 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:3050 |
| SP::cSPUIGlobalUICiv::SetCommScreenVisibility | 0x00e063d0 | 0x00e063b0 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2962 |
| SP::cSPUIGlobalUICiv::PostLoadUIRestore | 0x00e065c0 | 0x00e065a0 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:3026 |
| cSPUIGlobalUICiv_s00e0_6220::Update | 0x00e06220 | 0x00e06200 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2920 |
| cSPUIGlobalUICiv_s00e0_43c0::OnPlayerCivChanged | 0x00e04aa0 | 0x00e04a70 | complete-not-exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2332 |
| SP::cSPUIGlobalUICiv::DeactivateCommRelPanel | 0x00e04960 | 0x00e04930 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2284 |

**Attention flash on the civ comm button**

- What the game does: FlashCivCommButton applies a blink material ('ui_material_blink -color (2,2,2)') to a window. The string is set in the SPUIGlobalUICiv code path at about lines 2326 and 2328. This is the visual cue that a civ needs attention.
- What a mod could do: Trigger the same attention flash from a script when a civ event happens, for example when a civ contacts the player.
- Luau API suggested: `ui.flash(window, 'blink') / game.ui.flashCivButton(civId)`
- Access: call. Value: low. Difficulty: easy.
- Data: Material string L"ui_material_blink -color (2,2,2)" passed to SPUIHelpers_SetWindowSPMaterial.
- Trust: not checked against the source. Read from the decompiled C++ only; not tested in the game. The trigger that calls FlashCivCommButton is not in this batch, so the event source is unknown.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUIGlobalUICiv::FlashCivCommButton | 0x00e04a50 | 0x00e04a20 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2317 |

**City color and foreign city mood**

- What the game does: GetColor returns the city's display color from its civilization data. GetForeignCityMood returns a mood value for a foreign object.
- What a mod could do: Read a city's color or a foreign city's mood for a HUD or AI.
- Luau API suggested: `game.city(id).color()`
- Access: call. Value: low. Difficulty: easy.
- Trust: not checked against the source. The mood computation is not in the batch. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::GetColor | 0x00bd99e0 | 0x00bd9b30 | exact | src/game/SPGonzago/SPCity.cpp:6120 |
| GetForeignCityMood | 0x00bd9a80 | 0x00bd9bd0 | exact | src/game/SPGonzago/SPCity.cpp:6128 |

**Relationship-to-player tooltip for a city**

- What the game does: GetPlayerRelationshipValueForUI returns the relationship value shown to the player for a city, and the city tooltip is built with the text "City\nRelationship To Player = %.1f".
- What a mod could do: Read the player-to-city relationship value a player sees, or change the tooltip text.
- Luau API suggested: `game.city(id).relationshipToPlayer()`
- Access: call, read-field. Value: medium. Difficulty: easy.
- Data: String "City\nRelationship To Player = %.1f" at SPCity.cpp:8210.
- Trust: verified by name only (function bodies not read). Source is a match slice, not the readable file. Read from code only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::GetPlayerRelationshipValueForUI | 0x00bd80d0 | 0x00bd8220 | exact | match/slices/s00bd70b0/s00bd70b0.cpp |

### City structure: geometry, walls, buildings and turrets

Where a city is, how big it is, what stands in it and how buildings are damaged and removed.

**City center, radius, containment and walls**

- What the game does: GetCityRadius returns the radius. GetCenter and GetCityCenter (TSV) return the center. GetWallsCenter (source name for 00bd9480) returns the walls center. ContainsPoint and IsWithinRadius test whether a point is in the city. PointInsideWall (cCityWalls) tests a point against the walls. GetContinent returns the planet continent.
- What a mod could do: Ask whether an object is inside a city, get a city's center or radius for placement, or spawn things at the city boundary.
- Luau API suggested: `game.city(id).contains(pos) ; game.city(id).radius()`
- Access: call. Value: high. Difficulty: easy.
- Data: Wall settings are in the cities tuning (kWallBuildingBuffer, kMinNumWallSegments, kDistBetweenWallPosts).
- Trust: verified in code (functions read). Two center functions: 00bd9480 gives the wall centre, 00bd9ca0 gives the city hall position, which can differ. ContainsPoint returns false when the city has no walls. IsWithinRadius takes an extra margin. Offsets are header names. Not tried in game.
- Review note: GetCityRadius (returns mpLayoutWalls->mRadius), GetWallsCenter (mpCityWalls->GetCenter), GetCenter (city hall position), ContainsPoint (walls->ContainsPoint), IsWithinRadius (distance to wall center < wall radius + extra) read. Dev name GetCityCenter for 00bd9480 matches the walls-center body; the city centre proper is 00bd9ca0 (city hall position). Not read: 00bec0f0 and 00bd8210 bodies.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::GetCityRadius | 0x00bd9470 | 0x00bd95c0 | exact | src/game/SPGonzago/SPCity.cpp:6019 |
| cCity::GetCenter | 0x00bd9ca0 | 0x00bd9df0 | exact | src/game/SPGonzago/SPCity.cpp:6207 |
| SP::cCity::GetCityCenter | 0x00bd9480 | 0x00bd95d0 | exact | src/game/SPGonzago/SPCity.cpp:6025 |
| cCity::ContainsPoint | 0x00bd9c00 | 0x00bd9d50 | exact | src/game/SPGonzago/SPCity.cpp:6181 |
| cCity::IsWithinRadius | 0x00bd9c30 | 0x00bd9d80 | exact | src/game/SPGonzago/SPCity.cpp:6191 |
| cCityWalls::PointInsideWall | 0x00bec0f0 | 0x00bec240 | exact | src/game/SPGonzago/SPCity.cpp:11203 |
| SP::cCity::GetContinent | 0x00bd8210 | 0x00bd8360 | exact | src/game/SPGonzago/SPCity.cpp:5323 |

**City walls: inner-wall test and fields**

- What the game does: PointInsideInnerWall tests whether a point is closer to the wall centre than the inner radius. The wall save record has fields for axis, wall size, style, level, applied stamp and wall offset, and a dock and city pointer.
- What a mod could do: Check if a position is inside a city's walls; read or set wall style and level from a mod.
- Luau API suggested: `game.walls.isInside(cityId, x, y, z); game.walls.setLevel(cityId, n)`
- Access: call, read-field, write-field. Value: medium. Difficulty: easy.
- Data: Wall fields: mCenterAxis, mpCity, mpDock, mWallSize, mStyle, mLevel, mAppliedStamp, mWallOffset; mInnerRadius; centre from the spatial sub-object.
- Trust: verified in code (functions read). Setting level or style without the view refresh was not checked. Not tested in game.
- Review note: PointInsideInnerWall matches (distance to centre < mInnerRadius). Serializer descriptor table lists mCenterAxis 0x338, mpCity 0x264, mpDock 0x10c, mWallSize 0x254, mWallOffset 0x34c, mStyle 0x344, mLevel 0x348, mAppliedStamp 0x350.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityWalls::PointInsideInnerWall | 0x00bec140 | 0x00bec290 | exact | src/game/SPGonzago/SPCityWalls.cpp:205 |
| $E229 | 0x0132ea70 | 0x0132ea70 | exact | src/game/SPGonzago/SPCityWalls.cpp:217 |

**City wall construction and teardown**

- What the game does: cCityWalls::FUN_00bec060 releases the wall noun, the wall building and the spatial object. FillPoints (00bed3c0, exact) and S::FUN_00bed460 (complete-not-exact) set up the wall point set for a city.
- What a mod could do: Hook wall teardown or read the wall point set.
- Luau API suggested: `ribosome.on('walls.destroyed', fn)`
- Access: hook. Value: low. Difficulty: medium.
- Trust: not checked against the source. Teardown order is copied from the decompile; a hook here may run during cleanup.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCityWalls::FUN_00bec060 (teardown) | 0x00bec060 | 0x00bec1b0 | exact | src/game/SPGonzago/_at_00be0000.cpp:1102 |
| S::FillPoints | 0x00bed3c0 | 0x00bed510 | exact | src/game/SPGonzago/_at_00be0000.cpp:1584 |
| S::FUN_00bed460 | 0x00bed460 | 0x00bed5b0 | complete-not-exact | src/game/SPGonzago/_at_00be0000.cpp:1590 |

**City walls and gate positions**

- What the game does: cCityWalls computes its center and places gate positions: RequestGatePosition (partial) and FindNearestPosition choose a gate spot in a direction from the city center, scaled by the outer radius. UpdateGatePosition moves a wall noun (type 0x018c88e4, created if missing) to a gate slot and fires event 0x065658d2. GetIsWallBuilt is true when the wall building is one of two types (0xf8c9566d, 0xc809402a).
- What a mod could do: Read or move gate positions, or check whether walls are built for a city.
- Luau API suggested: `game.city(id).walls.built ; game.city(id).walls.gates()`
- Access: read-field, write-field, event. Value: medium. Difficulty: medium.
- Data: Wall noun type 0x018c88e4; event 0x065658d2; built-wall building types 0xf8c9566d and 0xc809402a
- Trust: not checked against the source. The partial routine is not fully trusted. Gate choice rules beyond the direction math were not read.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCityWalls::GetCenter | 0x00bec190 | 0x00bec2e0 | exact | src/game/SPGonzago/_at_00be0000.cpp:1137 |
| cCityWalls::RequestGatePosition | 0x00bec460 | 0x00bec5b0 | partial | src/game/SPGonzago/_at_00be0000.cpp:1148 |
| cCityWalls::FindNearestPosition | 0x00bec660 | 0x00bec7b0 | exact | src/game/SPGonzago/_at_00be0000.cpp:1193 |
| cCityWalls::UpdateGatePosition | 0x00bec790 | 0x00bec8e0 | exact | src/game/SPGonzago/_at_00be0000.cpp:1219 |
| cCityWalls::GetIsWallBuilt | 0x00bec860 | 0x00bec9b0 | equivalent | src/game/SPGonzago/_at_00be0000.cpp:1239 |

**Building classes and delete paths**

- What the game does: Constructors exist for city hall, industry, house, entertainment and scenario buildings. Industry and entertainment have Delete routines (with flags). cBuilding::PushCoord appends a coordinate value to the building's vector.
- What a mod could do: Count or react to buildings of each class, or hook Delete to catch a building being destroyed.
- Luau API suggested: `ribosome.on('building.destroyed', fn(building, class))`
- Access: hook, read-field. Value: medium. Difficulty: medium.
- Data: Building class names; Delete flags byte
- Trust: not checked against the source. Hooks would be on the Delete routines only; no game test of destruction timing.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cBuildingCityHall ctor | 0x00bd1af0 | 0x00bd1c40 | exact | src/game/SPGonzago/_at_00bd0000.cpp:715 |
| cBuildingIndustry ctor | 0x00bd1b70 | - | exact | src/game/SPGonzago/_at_00bd0000.cpp:732 |
| cBuildingIndustry::Delete | 0x00bd1bb0 | 0x00bd1dd0 | exact | src/game/SPGonzago/_at_00bd0000.cpp:743 |
| cBuildingHouse ctor | 0x00bd1c00 | 0x00bd1d50 | exact | src/game/SPGonzago/_at_00bd0000.cpp:758 |
| cBuildingEntertainment ctor | 0x00bd1c40 | 0x00bd1d90 | exact | src/game/SPGonzago/_at_00bd0000.cpp:769 |
| cBuildingEntertainment::Delete | 0x00bd1c80 | - | exact | src/game/SPGonzago/_at_00bd0000.cpp:780 |
| cBuilding::PushCoord | 0x00bd1ab0 | 0x00bd1c00 | exact | src/game/SPGonzago/_at_00bd0000.cpp:708 |
| cBuildingScenario ctor | 0x00bd2600 | 0x00bd2750 | exact | src/game/SPGonzago/_at_00bd0000.cpp:1081 |

**Building counts and empty slots**

- What the game does: Counts buildings and turrets in a city: CountEmptyTurrets and CountEmptyBuildings count empty slots, GetActiveBuildingCount and GetTotalBuildingCount count buildings. A helper reports whether a building layout flag is set.
- What a mod could do: Show how many free building or turret slots a city has, or gate a build action on it.
- Luau API suggested: `game.city(id).emptyBuildings()`
- Access: call. Value: medium. Difficulty: easy.
- Trust: verified in code (functions read). Dev name for 00bd9bb0 disagrees with the body; the body counts empty buildings. Total/active counts were not found. 00bd9b50 was not read. Not tried in game.
- Review note: 00bd9b70 is CountEmptyTurrets and 00bd9bb0 is CountEmptyBuildings in the source (object count 0 in each slot); the dev name GetActiveBuildingCount for 00bd9bb0 conflicts, so 'active' and 'total' counts are not shown in these bodies. Only the two empty-slot counters are confirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::CountEmptyTurrets | 0x00bd9b70 | 0x00bd9cc0 | exact | src/game/SPGonzago/SPCity.cpp:6147 |
| SP::cCity::GetActiveBuildingCount | 0x00bd9bb0 | 0x00bd9d00 | exact | src/game/SPGonzago/SPCity.cpp:6164 |
| SP::cCity::GetTotalBuildingCount | 0x00bd9b50 | 0x00bd9ca0 | exact | match/synth/ptr_diff_count.cpp |

**Building placement from the radius menu**

- What the game does: HandleMenuItem maps menu IDs 0x321 to 0x32f to a radius table entry (groups of five). For each, it finds the city's civ model type key and calls the city to place the building of that type at that slot. Other IDs open the planet menu or other sub-menus.
- What a mod could do: Place a building type in a city slot from a mod; read which building the menu would place.
- Luau API suggested: `game.city.placeBuilding(cityId, row, col, buildingKey)`
- Access: call, hook. Value: medium. Difficulty: medium.
- Data: Menu ID range 0x321 to 0x32f; quotient and remainder give the table row and column; civ GetModelTypeKey; city method BDDDA0 with (quot, rem, key, 0).
- Trust: not checked against the source. The city method is a guessed name (FUN_00bddda0 in the code). Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityInputStrategy::HandleMenuItem | 0x00cf31f0 | 0x00cf3350 | exact | src/game/SPGonzago/SPCityInputStrategy.cpp:2039 |

**Building damage effects**

- What the game does: cBuildingView::HandleSimulationUpdate (in space mode) updates the building's view: it sets up damage flags once, and when the building is damaged it spawns and places damage effects at sets of transforms. ConfigureBuildingView sets the building colour from the city, and a building with damage state 2 gets its damage effect.
- What a mod could do: Show a damage effect on a building from a mod; change the colour of a building view; hide damage effects.
- Luau API suggested: `game.buildingView.spawnDamage(buildingId, effectKey)`
- Access: call, read-field, write-field. Value: medium. Difficulty: medium.
- Data: Damage state 2 from the building's GetDamageState; effect keys 0x4cad362, 0x4cb1631, 0x4cad3a8, 0x4cb1632; transform index mDamageEffectXformIndex0.
- Trust: not checked against the source. Effect keys are hashes whose content was not checked. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cBuildingView::HandleSimulationUpdate | 0x00e8a510 | 0x00e8a4f0 | equivalent | src/game/SPGonzago/SPCityViews.cpp:2670 |
| SP::cBuildingView::ConfigureBuildingView | 0x00e88e10 | 0x00e88df0 | equivalent | src/game/SPGonzago/SPCityViews.cpp:2174 |
| SP::cBuildingView::SpawnAndPlaceDamageEffects | 0x00e89530 | 0x00e89510 | exact | match/slices/s00e89530/s00e89530.cpp |

**Turret placement and facing the target**

- What the game does: FaceTarget finds the farthest free turret slot, reserves it for a new noun, places it at the slot's position and orients it to face away from the city reference point using the planet's surface orientation. A companion function FaceSlot does the same for a given slot index.
- What a mod could do: Place a turret at the city's farthest free slot from a script, or read where a city's turrets point.
- Luau API suggested: `game.city(id).addTurret() ; game.city(id).turrets()`
- Access: call. Value: medium. Difficulty: medium.
- Data: Layout slots with mPosition; mpCityData2f0 receives a callback.
- Trust: not checked against the source. TSV dev name AddTurretAutoPosition does not match the function at this line (FaceTarget). Partial status. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::AddTurretAutoPosition | 0x00be3850 | 0x00be39a0 | partial | src/game/SPGonzago/SPCity.cpp:9486 |
| SP::cAgentAction::FaceSlot | 0x00be3990 | 0x00be3ae0 | partial | src/game/SPGonzago/SPCity.cpp:9520 |
| SP::cCity::GetTurrets | 0x00be5700 | 0x00be5850 | exact | match/slices/s00be4c00/s00be4c00.cpp |
| SP::cCity::RemoveTurret | 0x00be2070 | 0x00be21c0 | exact | match/slices/s00be2070/s00be2070.cpp |

**Spawning a city object at a position**

- What the game does: SP::CreateCityObject creates a city object at a given position with a parameter block. ClearCreature and NotifySectionObject are small helpers on cCity that clear a creature reference and notify a section object.
- What a mod could do: Place a new city (or city-type object) at a chosen spot on a planet from a mod.
- Luau API suggested: `game.spawnCity(pos, params)`
- Access: call. Value: medium. Difficulty: hard.
- Data: Parameter block pParams (layout not shown in batch).
- Trust: not checked against the source. The parameter block layout is not in the batch. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CreateCityObject | 0x00bd9d70 | 0x00bd9ec0 | exact | src/game/SPGonzago/SPCity.cpp:6231 |
| cCity::ClearCreature | 0x00bd9dd0 | 0x00bd9f20 | exact | src/game/SPGonzago/SPCity.cpp:6243 |

**Vehicle-like objects take city position, specialty and eight offset points**

- What the game does: cVehicleLike::Init copies the city's position and orientation, takes its specialty to pick a vehicle class (or uses a given model id), and fills eight point slots from a fixed offset table. RecomputeGameData (00bef4e0) refreshes the data after a change. Locator position and orientation setters are only change-checked.
- What a mod could do: Read a vehicle's class and spawn points, or override the specialty-to-class mapping.
- Luau API suggested: `game.vehicle(id).model ; game.vehicle(id).points`
- Access: read-field, write-field. Value: medium. Difficulty: medium.
- Data: Vehicle specialty field; g_PointOffsets table (eight entries)
- Trust: not checked against the source. The specialty-to-class mapping was not read in full.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cVehicleLike::Init | 0x00beeb70 | 0x00beecc0 | equivalent | src/game/SPGonzago/_at_00be0000.cpp:1966 |
| cVehicleLike::RecomputeGameData | 0x00bef4e0 | 0x00bef630 | exact | src/game/SPGonzago/_at_00be0000.cpp:2009 |

**Planet noun log and state**

- What the game does: cSPPlanetNoun has log reset and set, state push functions and OnNoun(id), which handles a notification by id. These are the per-planet records that cities and trade use.
- What a mod could do: React to planet-level noun notifications by id, or read the log.
- Luau API suggested: `ribosome.on('planetNoun.notify', fn)`
- Access: event, call. Value: low. Difficulty: medium.
- Data: Notification id argument.
- Trust: not checked against the source. Meaning of the ids is not in this batch. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPPlanetNoun::OnNoun | 0x00be1820 | 0x00be1970 | exact | src/game/SPGonzago/SPCity.cpp:9135 |
| SP::cSPPlanetNoun::ResetLog | 0x00be10d0 | 0x00be1220 | exact | src/game/SPGonzago/SPCity.cpp:8944 |

**Inter-city road paths**

- What the game does: BuildPath draws a road between two cities. It takes each city's wall position facing the other city, falls back to a requested wall position when one is missing, and builds a curve with the 'landAvoidCities' curve parameters. It then trims the curve where it enters the second city's wall radius. MakePathData is the same entry in the TSV.
- What a mod could do: Change the path of roads between cities, or add a road between two chosen cities.
- Luau API suggested: `ribosome.roads.build(cityA, cityB)`
- Access: call, write-field, tuning. Value: low. Difficulty: medium.
- Data: Mesh name 'IntercityRoadMesh'; curve parameters 'landAvoidCities' (0x1565b54)
- Trust: verified in code (functions read). Trimming rule not fully checked against the curve builder.
- Review note: BuildPath read: wall positions facing each other, falls back to RequestPosition(5) when the position equals the default, builds a curve with the land-avoid-cities params and trims where it enters city 2's wall radius. Matches. MakePathData dev name is the TSV label for the BuildPath body.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cInterCityRoad::MakePathData | 0x00c41360 | 0x00c414c0 | equivalent | src/game/SPGonzago/SPInterCityRoad.cpp:510 |
| SP::cInterCityRoad::cInterCityRoad | 0x00c40f10 | 0x00c41070 | exact | src/game/SPGonzago/SPInterCityRoad.cpp:463 |
| SP::cInterCityRoad::AsInterface | 0x00c40cd0 | 0x00c40e30 | exact | src/game/SPGonzago/SPInterCityRoad.cpp:364 |
| SP::cInterCityRoad::Write | 0x00c40d40 | 0x00c40ea0 | exact | src/game/SPGonzago/SPInterCityRoad.cpp:397 |
| SP::cInterCityRoad::Read | 0x00c40de0 | 0x00c69ea0 | exact | src/game/SPGonzago/SPInterCityRoad.cpp:415 |

### Culture, riots and city mood

Cultural attack targets, anger and riots, community effects and disease flags.

**Cultural attack state and best target**

- What the game does: GetBestCulturalTarget chooses a target from the city's cultural-target lists for a carrier, looking at two categories (or one if the carrier's flag is set) and preferring targets already attacked by this city. IsUnderCulturalAttack returns true when any city in the list has state 2. IsCultureActive and ClearCultureState read and clear the culture timer state. Cultural targets can add and remove attackers and emit culture effect points around the city.
- What a mod could do: Ask whether a city is being culturally attacked, find the city's current culture target, or clear a culture attack. A mod could react to a city being converted or to culture targets changing.
- Luau API suggested: `game.city(id).isUnderCulturalAttack() ; ribosome.on('city.cultureAttackStarted', fn) (needs a hook on the state change)`
- Access: call, read-field, event. Value: medium. Difficulty: medium.
- Data: Culture state is a city field set; cultural target lists are per-city vectors.
- Trust: verified in code (functions read). IsUnderCulturalAttack tests state value 2 on list members, which is a guess at the meaning of state 2. Read from code only; not tried in game.
- Review note: GetBestCulturalTarget and IsUnderCulturalAttack read: the latter returns true when any target in the city's four-slot list has state field 1d8 == 2. Best-target code picks among slots 0..2 (or slot 3 only when carrier flag is 1), preferring targets matching the carrier's target. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::GetBestCulturalTarget | 0x00bd8d70 | 0x00bd8ec0 | equivalent | src/game/SPGonzago/SPCity.cpp:5777 |
| SP::cCity::IsUnderCulturalAttack | 0x00bd8f30 | 0x00bd9080 | exact | src/game/SPGonzago/SPCity.cpp:5833 |
| SP::cCity::IsCultureActive | 0x00bd9fa0 | 0x00bda0f0 | exact | src/game/SPGonzago/SPCity.cpp:6258 |
| SP::cCity::ClearCultureState | 0x00bda0a0 | 0x00bda1f0 | exact | src/game/SPGonzago/SPCity.cpp:6279 |
| SP::cCulturalTarget::RemoveAttacker | 0x00bdad60 | 0x00bdaeb0 | equivalent | src/game/SPGonzago/SPCity.cpp:6545 |
| SP::cCulturalTarget::GetCity | 0x00bd84e0 | 0x00bd8630 | exact | src/game/SPGonzago/SPCity.cpp:5425 |

**Culture anger accrues and riots start from a timer**

- What the game does: cCulturalTarget::IncrementAnger advances a small counter (comment in source: 0 goes to 1, otherwise +5). cCity::IsRiotOn is a predicate on a flag plus a timer below 50 (from the source comment; body not decompiled in the source tree). cCity::ReadyToBuy (Sim::FUN_00bd7fc0) is true when the argument is not the current virtual-slot value, equals the stored selection (+0x75c), and the needs-upgrade meter (+0x758) is at least 100. Address 00bd8110 only resets the terraforming manager; it is not a city-size rule.
- What a mod could do: Read riot state, nudge anger, or force ReadyToBuy true by hooking the predicates. A city-size cap hook is not supported by this code.
- Luau API suggested: `ribosome.on('city.riot', fn) ; game.city(id).anger`
- Access: read-field, write-field, event, hook. Value: medium. Difficulty: medium.
- Data: Anger counter at cCulturalTarget +0x214; city timer and flag bits; upgrade meter float at Sim +0x758, selection at +0x75c, threshold 100
- Trust: verified in code (functions read). Two of four function bodies are only comments in the source. The dev name GetMaxCitySizeInSpaceGame for 00bd8110 disagrees with the code (terraforming reset). Offsets are header names. Not tried in game.
- Review note: Only comments exist for 00bd7c80/00bd7df0 (source has no bodies): IncrementAnger 0 -> 1 else +5; IsRiotOn 'flag set and timer < 50' (not 'in range'). ReadyToBuy (bd7fc0) body read: false if the arg equals vtable slot 0x4c result, requires arg == selection at +0x75c and meter +0x758 >= 100. 00bd8110 is NOT GetMaxCitySizeInSpaceGame: its body just calls the terraforming manager's reset (0xbbe5f0); that claim removed. The +0x214 anger offset and city riot timer claims are not supported by any read body.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCulturalTarget::IncrementAnger | 0x00bd7c80 | 0x00bd7dd0 | exact | src/game/SPGonzago/_at_00bd70b0_b.cpp:82 |
| SP::cCity::IsRiotOn | 0x00bd7df0 | 0x00bd7f40 | exact | src/game/SPGonzago/_at_00bd70b0_b.cpp:106 |
| SP::cCity::ReadyToBuy | 0x00bd7fc0 | 0x00bd8110 | exact | src/game/SPGonzago/_at_00bd70b0_b.cpp:124 |
| SP::cCity::GetMaxCitySizeInSpaceGame | 0x00bd8110 | 0x00bd8260 | exact | src/game/SPGonzago/_at_00bd70b0_b.cpp:139 |

**Cultural target struct: attackers, gates and crowd state**

- What the game does: cCulturalTarget holds the attack state, the attacker and attack-order vectors, a gate index, a hit sphere, the last dancing and angry crowd fractions, and the anger level. ContainsInt is a plain search over an int vector and is used when checking membership.
- What a mod could do: Read the attack and crowd state of a city under culture attack, or react when attackers are added.
- Luau API suggested: `game.city(id).attackers() ; ribosome.on('city.attacked', fn)`
- Access: read-field, event. Value: medium. Difficulty: medium.
- Data: cCulturalTarget fields: attack state +0x1d8, attacker political id +0x1dc, attackers +0x1f4, gate index +0x1d4, hit sphere +0x208, crowd fractions +0x20c and +0x210, anger +0x214
- Trust: not checked against the source. Field names are from struct declarations in the batch, not confirmed in game. Only the search helper was matched exactly.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| ContainsInt | 0x00bda6a0 | 0x00bda7f0 | exact | src/game/SPGonzago/_at_00bda190.cpp:162 |

**Four culture target slots per city with bucket populations**

- What the game does: cCity keeps four culture target entries. GetCultureTarget clamps the index to 0 to 3. SetCultureTargetBuckets sets two max-population buckets for an entry. SetTarget810 swaps the target game-data object at +0x810 with reference counting.
- What a mod could do: Read and set which population buckets a culture target uses, or set the target object for a city.
- Luau API suggested: `game.city(id).culture[i].buckets ; game.city(id).setTarget(obj)`
- Access: read-field, write-field. Value: medium. Difficulty: easy.
- Data: tCultureTargetInfo size 0x80; mBucketMaxPopulation[0..1]; target object at +0x810
- Trust: not checked against the source. Bucket meaning inferred from the field name. Reading the whole target info struct was not done.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCity::GetCultureTarget | 0x00bd9e80 | 0x00bd9fd0 | exact | src/game/SPGonzago/_at_00bd91e0.cpp:352 |
| cCity::SetCultureTargetBuckets | 0x00bd9ea0 | 0x00bd9ff0 | exact | src/game/SPGonzago/_at_00bd91e0.cpp:360 |
| cCity::SetTarget810 | 0x00bda120 | 0x00bda270 | exact | src/game/SPGonzago/_at_00bd91e0.cpp:369 |

**Community bubbles and effects**

- What the game does: cCommunity::EmitBubbleAt adds a bubble at a point with a weight and id to the player's bubble list (or ends the player's state when the id matches the player's empire id). EmitBubbles and cSimObject::EmitCulturalEffect and FillCulturalTargetPoints drive the bubble and culture visuals.
- What a mod could do: Show a bubble or culture effect at a point to signal an event in the city, or react to community changes.
- Luau API suggested: `game.community(id).emitBubble(pos, weight)`
- Access: call. Value: low. Difficulty: medium.
- Data: Bubble record: position, weight, id.
- Trust: not checked against the source. Bubble meaning is inferred from the names. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommunity::EmitBubbleAt | 0x00bdff50 | 0x00be00a0 | exact | src/game/SPGonzago/SPCity.cpp:8607 |
| cCommunity::EmitBubbles | 0x00bdfd30 | 0x00bdfe80 | equivalent | src/game/SPGonzago/SPCity.cpp:8593 |
| cSimObject::EmitCulturalEffect | 0x00bdb0b0 | 0x00bdb200 | equivalent | src/game/SPGonzago/SPCity.cpp:6644 |
| cSimObject::FillCulturalTargetPoints | 0x00bdaf50 | 0x00bdb0a0 | equivalent | src/game/SPGonzago/SPCity.cpp:6609 |
| cSimObject::UpdateAggregationRadius | 0x00bdaea0 | 0x00bdaff0 | equivalent | src/game/SPGonzago/SPCity.cpp:6593 |

**City disease and visit-effect flags**

- What the game does: cCity::SetNumDiseased stores a count and clamps negatives to zero (field u2f4); a sibling setter does the same for u2f8. SetVisitEffectActive sets a flag and a float on the city.
- What a mod could do: Set how many citizens of a city are diseased, or start the visit effect (e.g. show an effect when a visitor arrives).
- Luau API suggested: `game.city(id).setDiseased(n)`
- Access: write-field, call. Value: low. Difficulty: easy.
- Data: Fields u2f4 (diseased count), u2f8 (sibling count).
- Trust: not checked against the source. What reads u2f4 and u2f8 is not in this batch, so the gameplay effect of a disease count is not confirmed. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCity::SetNumDiseased | 0x00bd8140 | 0x00bd8290 | exact | src/game/SPGonzago/SPCity.cpp:5296 |
| SP::cCity::SetVisitEffectActive | 0x00bd8380 | 0x00bd84d0 | exact | src/game/SPGonzago/SPCity.cpp:5387 |

**Culture attack behavior (stub) and stage groups**

- What the game does: CultureAttack_Activate and CultureAttack_Tick are empty in this source; the work is in CultureAttack_Deactivate (which takes a culture-attack info record) and RemoveFromCultureStageGroup, which removes a citizen from a culture circle and from the stage group for a given stage.
- What a mod could do: Track which citizens are in a culture-stage group, or move citizens between stages from a mod.
- Luau API suggested: `game.citizen(id).removeFromCultureGroup(stage)`
- Access: call, event. Value: low. Difficulty: medium.
- Data: Culture stage groups: tree member mStageGroups[stage] and mCircles[stage]; info record tCultureAttackInfo.
- Trust: not checked against the source. Activate and Tick are empty here, so the real culture logic may live in another file. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CitizenTree::CultureAttack_Activate | 0x00d979b0 | 0x00d97910 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:3182 |
| SP::CitizenTree::RemoveFromCultureStageGroup | 0x00d97d40 | 0x00d97ca0 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:3187 |
| SP::CitizenTree::CultureAttack_Deactivate | 0x00d980e0 | 0x00d98040 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:3199 |

### Citizens and their behaviors

The citizen creatures that walk through a city: decisions, crowd behavior, visuals and the creature-citizen record.

**Citizen decision functions (what a citizen reacts to)**

- What the game does: Each citizen behavior-tree decision returns a score in [0,1] and fills a stimulus payload. OutsideCity_Decide returns 1 when the citizen is farther from the city center than the wall radius. AttackNearbyTribe_Decide picks a neighbor from another tribe that is a valid target. DetectNearbyCreature_Decide picks any nearby creature that is not itself. ForcedDeath_Decide returns 1 when the citizen is beyond a squared distance from the camera (gForcedDeathDistSq, initialized once). ArtifactHeld_Decide returns 1 when the owner holds an artifact. Other decisions handle damaged buildings, fire and nearby creatures.
- What a mod could do: Make citizens react to a creature type, to a tribe at war, to the camera, or to an artifact. A mod could change the distance thresholds or add a new decision.
- Luau API suggested: `ribosome.citizen.onDecide('DetectNearbyCreature', fn) ; game.tuning.set('citizen.forcedDeathDistance', d)`
- Access: hook, read-field, write-field, event. Value: medium. Difficulty: medium.
- Data: Stimulus payload at citizen +0x5a8; object interface ids 0x4f176642 (tribe) and 0xd0036e08 (creature); gForcedDeathDistSq (squared distance).
- Trust: verified in code (functions read). Decide functions return 1.0 or 0.0 (not a graded score). Behaviour-tree weighing is in the engine, not read. The +0x5a8 offset is a header name only. gForcedDeathDistSq is set from a constant on first call, so a hook on ForcedDeath_Decide is easier than editing the global. Not tried in game.
- Review note: Read all five Decide functions. OutsideCity (wall radius vs distance from city loco), AttackNearbyTribe (interface 0x4f176642, IsValidTarget, not self), DetectNearbyCreature (interface 0xd0036e08, not self), ForcedDeath (returns 0 early if loco Slot48, else camera distance squared > gForcedDeathDistSq) and ArtifactHeld (owner exists, not-held flag clear, artifact set) match. The stimulus payload at +0x5a8 is the field name mStimulusPayload_5a8; it belongs to the target object, written into stimuli+4. The 'ribosome.citizen.onDecide' and 'game.tuning' names are invented. A hook returning 0 or 1 is the practical route.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CitizenTree::OutsideCity_Decide | 0x00d941e0 | 0x00d94140 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2522 |
| SP::CitizenTree::AttackNearbyTribe_Decide | 0x00d943b0 | 0x00d94310 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2565 |
| SP::CitizenTree::DetectNearbyCreature_Decide | 0x00d94440 | 0x00d943a0 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2593 |
| SP::CitizenTree::ForcedDeath_Decide | 0x00d94610 | 0x00d94570 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2621 |
| SP::CitizenTree::ArtifactHeld_Decide | 0x00d946e0 | 0x00d94640 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2648 |
| SP::CitizenTree::AttackNearbyCreature_Decide | 0x00d94590 | 0x00d944f0 | exact | match/slices/s00d93fd0/s00d93fd0.cpp |
| SP::CitizenTree::DamagedBuilding_Decide | 0x00d94f40 | 0x00d94ea0 | exact | match/slices/s00d94f40/s00d94f40.cpp |
| SP::CitizenTree::ExtinguishBuilding_Decide | 0x00d94fb0 | 0x00d94f10 | exact | match/slices/s00d94fb0/s00d94fb0.cpp |

**UFO waving, abduction reaction, alien greeting and hostile aliens**

- What the game does: UfoWaving_Tick, UfoOpenClump_Tick and UfoWorship_Activate handle citizens reacting to a UFO: they wave, open in a clump, or worship, using animation ids near 0x2481db0 and random positions on the planet model. ReactToAbduction_Activate interrupts the citizen with one of three reaction animations (0x2481dd4 plus a random index) and clears its stimuli. HostileAlien_Activate moves the citizen toward the city center, facing it, and HostileAlien_Tick returns true when the citizen has at most one state. AlienGreeting_Activate starts the greeting. ChangeAllegianceToAttacker_Activate switches a citizen's allegiance to its attacker.
- What a mod could do: Trigger an abduction reaction, make citizens worship a new UFO, or change which side a citizen supports after an attack. A mod could hook these to show new reactions or to score events.
- Luau API suggested: `game.citizen(id).playReaction(kind) ; ribosome.on('citizen.abducted', fn)`
- Access: hook, event, call. Value: low. Difficulty: medium.
- Data: Animation ids: 0x2481db0 (UFO wave/open), 0x2481dd4 + random index (abduction reaction), 0x4fe76c4 (allegiance change); stimuli clear flag 0x1000.
- Trust: verified in code (functions read). Animation id meanings are inferred from names and use. The HostileAlien_Tick check is on a state count, not health. Read from code only; not tried in game.
- Review note: Read UfoWaving_Tick (plays stimulus 0x100, interrupts with animation 0x2481dc7 when near goal), UfoOpenClump_Tick and HostileAlien_Activate (moves to the city centre facing it). The behaviours exist; sub-claims about the other functions were not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CitizenTree::UfoWaving_Tick | 0x00d90dd0 | 0x00d90d10 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:1315 |
| SP::CitizenTree::UfoOpenClump_Tick | 0x00d922f0 | 0x00d92260 | complete-not-exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:1935 |
| SP::CitizenTree::UfoWorship_Activate | 0x00d932e0 | 0x00d93240 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2269 |
| SP::CitizenTree::ReactToAbduction_Activate | 0x00d91390 | 0x00d91300 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:1607 |
| SP::CitizenTree::HostileAlien_Tick | 0x00d913d0 | 0x00d91340 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:1617 |
| SP::CitizenTree::HostileAlien_Activate | 0x00d94260 | 0x00d941c0 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2544 |
| SP::CitizenTree::AlienGreeting_Activate | 0x00d91480 | 0x00d913f0 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:1627 |
| SP::CitizenTree::ChangeAllegianceToAttacker_Activate | 0x00d93560 | 0x00d934c0 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2348 |

**Citizen firefighting, repair, policing and building entry**

- What the game does: RepairBuilding_Tick moves a citizen to repair a building. ExtinguishBuilding_Deactivate and DamagedBuilding_Decide handle fires. Policeman_Tick guards an area. EnterNearestBuilding_Activate and EnterCity_Activate send citizens into buildings or the city. FindClosest finds the closest building or combatant from a list with a predicate. IsDamaged and IsOnFire are state checks.
- What a mod could do: Make citizens repair or extinguish faster or differently, send citizens into a building, or find the nearest building for AI.
- Luau API suggested: `game.citizen(id).enterBuilding(b) ; game.citizen(id).isOnFire()`
- Access: call, read-field, event. Value: medium. Difficulty: medium.
- Data: Damage state from GetDamageState (combatant state).
- Trust: not checked against the source. Equivalent status on the policing and repair ticks. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CitizenTree::RepairBuilding_Tick | 0x00d93fd0 | 0x00d93f30 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2463 |
| SP::CitizenTree::ExtinguishBuilding_Deactivate | 0x00d963d0 | 0x00d96330 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2912 |
| SP::CitizenTree::Policeman_Tick | 0x00d964a0 | 0x00d96400 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2933 |
| SP::CitizenTree::EnterNearestBuilding_Activate | 0x00d97420 | 0x00d97380 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:3172 |
| SP::CitizenTree::EnterCity_Activate | 0x00d97720 | 0x00d97680 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:3177 |
| SP::FindClosest<eastl::vector<EA::AutoRefCount<SP::cBuilding>,eastl::sp_vector_allocator>,bool (__cdecl*)(SP::cBuilding *)> | 0x00d94c60 | 0x00d94bc0 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2785 |
| SP::CitizenTree::IsDamaged | 0x00d91320 | 0x00d91290 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:1583 |
| SP::CitizenTree::IsOnFire | 0x00d91360 | 0x00d912d0 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:1596 |

**Protest, panic, flee and crop-circle behaviors**

- What the game does: WildPanic_Tick, RunFromDanger_Tick and RunFromDanger_ChooseDestination handle citizens fleeing: they pick a destination (chosen with the planet's random world position) and move at a speed. Protest_Tick and Protest_Deactivate run a protest; CropCirclesAttract_Tick draws citizens to crop circles. SimFeedback_Activate picks a random route segment from the city's routes (probability 0.5 for each direction) and sets route choice probabilities. Deactivate functions stop each behavior.
- What a mod could do: Change how citizens flee or protest, send citizens to a custom spot, or set how a route is chosen (the source of sim feedback). A mod could react to a protest starting or ending.
- Luau API suggested: `ribosome.on('citizen.protestStart', fn) ; game.citizen(id).flee(pos)`
- Access: hook, event, call, tuning. Value: low. Difficulty: medium.
- Data: Protest duration from tuning (mProtestDuration), protest group angle, lurk and wander timers from the city tuning.
- Trust: verified in code (functions read). Destination and speed constants are in the tick functions and not all named. Read from code only; not tried in game.
- Review note: Read WildPanic_Tick and RunFromDanger_Tick: both pick a random lane point (MakeRandomWorldPosition) or destination, play one of three animations 0x2481dc8 + rand(3) and run; in space mode the city counter is incremented. Matches broadly.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::CitizenTree::WildPanic_Tick | 0x00d92fb0 | 0x00d92f10 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2160 |
| SP::CitizenTree::RunFromDanger_Tick | 0x00d92cc0 | 0x00d92c30 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2126 |
| SP::CitizenTree::RunFromDanger_ChooseDestination | 0x00d92990 | 0x00d92900 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2059 |
| SP::CitizenTree::Protest_Tick | 0x00d93230 | 0x00d93190 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2232 |
| SP::CitizenTree::CropCirclesAttract_Tick | 0x00d93160 | 0x00d930c0 | exact | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:2211 |
| SP::CitizenTree::SimFeedback_Activate | 0x00d96da0 | 0x00d96d00 | equivalent | src/game/SPGonzago/SPCitizenBehaviorTree.cpp:3070 |

**Reactions of nearby citizens to an event**

- What the game does: QuickReaction takes an event kind, a centre and a radius. Every creature in the city's list within the radius gets a stimulus added to its stimulus list with the event kind and the centre position. This is how a nearby event makes the crowd react.
- What a mod could do: Make a city's creatures react to a point on the map (a fire, a battle, a mod event); choose the kind of reaction.
- Luau API suggested: `game.crowd.react(cityId, eventKind, position, radius)`
- Access: call, hook. Value: medium. Difficulty: easy.
- Data: Stimulus type 0x4000 with a global stimulus value; event kind stored at stimulus offset 0x18; centre at 0x0c to 0x14.
- Trust: not checked against the source. Event-kind values are not named. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityVisualizer::QuickReaction | 0x00d590b0 | 0x00d59060 | complete-not-exact | src/game/SPGonzago/SPCityVisualizer.cpp:6275 |
| SP::cCityVisualizer::AddNearbySentient | 0x00d5ccf0 | 0x00d5cca0 | partial | src/game/SPGonzago/SPCityVisualizer.cpp:7794 |

**Rubbled-object and animal reactions**

- What the game does: UpdateRubbledObjectReactions reacts to rubbled (destroyed) objects in the city; UpdateAnimals handles animals in the city; AddAnimal (dev name) adds one.
- What a mod could do: Make citizens react to a destroyed building; add a scripted animal to a city.
- Luau API suggested: `game.crowd.reactToRubble(cityId)`
- Access: call. Value: low. Difficulty: medium.
- Data: Rubbled object list; animal list.
- Trust: not checked against the source. Partial code for UpdateAnimals. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityVisualizer::UpdateRubbledObjectReactions | 0x00d58d50 | 0x00d58d00 | exact | src/game/SPGonzago/SPCityVisualizer.cpp:6198 |
| SP::cCityVisualizer::UpdateAnimals | 0x00d58ea0 | 0x00d58e50 | partial | src/game/SPGonzago/SPCityVisualizer.cpp:6232 |

**Abandoned citizens and vehicles**

- What the game does: Abandoned citizens are a separate visualizer. MakeCitizensAbandonVehicle makes the citizens leave a vehicle, EjectCitizens ejects them from it, and OnTick runs their update each tick.
- What a mod could do: Make citizens abandon a vehicle for a scripted event (a crash, a landing).
- Luau API suggested: `game.crowd.abandonVehicle(vehicleId)`
- Access: call. Value: low. Difficulty: medium.
- Data: Abandoned-citizen visualizer object; citizen list.
- Trust: not checked against the source. Ejection direction and timing not traced. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAbandonedCitizenVisualizer::MakeCitizensAbandonVehicle | 0x00d5d360 | 0x00d5d310 | exact | src/game/SPGonzago/SPCityVisualizer.cpp:7841 |
| SP::cAbandonedCitizenVisualizer::EjectCitizens | 0x00d5cfd0 | 0x00d5cf80 | partial | src/game/SPGonzago/SPCityVisualizer.cpp:7798 |
| SP::cAbandonedCitizenVisualizer::OnTick | 0x00d58330 | 0x00d582e0 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:5796 |

**Citizen body scale and culture stages**

- What the game does: SetUpCitizenBodyScaleRanges computes the body-scale range for a species profile (three outputs). SetupCultureStages and SetupGeneralStages set up the citizens' stage animations for the culture and general cases.
- What a mod could do: Change how big the crowd citizens look for a species; change the culture stage animations for a mod species.
- Luau API suggested: `game.crowd.bodyScaleRange(speciesId)`
- Access: call, tuning. Value: low. Difficulty: medium.
- Data: Species profile input; three range outputs; culture stage objects.
- Trust: not checked against the source. Range values are not read here. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::SetUpCitizenBodyScaleRanges | 0x00d588a0 | 0x00d58850 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:6031 |
| SP::cCityVisualizer::SetupCultureStages | 0x00accf80 | 0x00accec0 | complete-not-exact | src/game/SPGonzago/SPCityVisualizer.cpp:2223 |
| SP::cCityVisualizer::SetupGeneralStages | 0x00d5c8c0 | 0x00d5c870 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:7732 |

**Citizen vignettes (scripted crowd scenes)**

- What the game does: The city visualizer picks and runs vignettes: UpdateVignettes runs them each tick, FindAppropriateVignette and AuditionForVignette choose one, SetupVignetteSpots places the citizens on spots, and StopVignetteInstance ends one. StartSpecialVignette starts a named special vignette.
- What a mod could do: Start a crowd scene for a mod event (a celebration after a capture, a protest after a loss); choose vignette spots; stop the current scene.
- Luau API suggested: `game.crowd.playVignette(name, cityId); game.crowd.stopVignette(cityId)`
- Access: call, event, hook. Value: low. Difficulty: hard.
- Data: Vignette info vector (tVignetteInfo); vignette tag hash 0x18eb4b7 passed to UpdateVignettes; spot list per vignette.
- Trust: verified in code (functions read). The function names come from the dev table; the source bodies are unnamed FUN_ functions with raw offsets. UpdateVignettes is a registry lookup in a different class. StartSpecialVignette (partial) was not read. Not tried in game.
- Review note: UpdateVignettes (00ad11f0) is cCastingManager::UpdateVignettes: it looks up a registry list by tag and returns the first free slot (or grows the list for tag 0x18eb45e); it is not a per-tick crowd-scene runner. The 'FindAppropriateVignette' body (00d5b6c0, FUN_ in source) picks an index from a table filtered by distance band, specialty, tier, size and flags (CityVehicles entries), which looks like a spawn-table picker. AuditionForVignette (00d5c470) tries to place an object in one of the elements. Names alone suggest crowd scenes; the code is weaker than that. Nothing here lets a script start a named crowd scene.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityVisualizer::UpdateVignettes | 0x00ad11f0 | 0x00ad1130 | exact | src/game/SPGonzago/SPCityVisualizer.cpp:5077 |
| SP::cCityVisualizer::FindAppropriateVignette | 0x00d5b6c0 | 0x00d5b670 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:7341 |
| SP::cCityVisualizer::AuditionForVignette | 0x00d5c470 | 0x00d5c420 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:7613 |
| SP::cCityVisualizer::SetupVignetteSpots | 0x00d57b50 | 0x00d57b00 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:5549 |
| SP::cCityVisualizer::StopVignetteInstance | 0x00d57f80 | 0x00d57f30 | complete-not-exact | src/game/SPGonzago/SPCityVisualizer.cpp:5674 |
| SP::cCityVisualizer::StartSpecialVignette | 0x00d5f4d0 | 0x00d5f480 | partial | - |

**Huddles, gates and city citizen reservation**

- What the game does: UpdateHuddles manages groups of citizens. ReserveGateCitizens and ReleaseGateCitizens take citizens for a city gate and give them back, and ReleaseCitizen and InitCitizenForGate handle the single-citizen steps.
- What a mod could do: Reserve crowd members for a scripted scene; release them after.
- Luau API suggested: `game.crowd.reserve(cityId, n); game.crowd.release(cityId)`
- Access: call, write-field. Value: low. Difficulty: medium.
- Data: Citizen list per city; gate reservation list.
- Trust: not checked against the source. Reservation semantics were not traced in full. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityVisualizer::UpdateHuddles | 0x00d5ae80 | 0x00d5ae30 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:7153 |
| SP::cCityVisualizer::ReserveGateCitizens | 0x00d5c720 | 0x00d5c6d0 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:7694 |
| SP::cCityVisualizer::ReleaseGateCitizens | 0x00d5b8d0 | 0x00d5b880 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:7388 |
| SP::cCityVisualizer::ReleaseCitizen | 0x00d57940 | 0x00d578f0 | exact | src/game/SPGonzago/SPCityVisualizer.cpp:5482 |
| SP::InitCitizenForGate | 0x00d57800 | 0x00d577b0 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:5453 |

**Police, worship posture, allegiance and artifacts**

- What the game does: UpdatePolice reacts to crowd members near a target (it re-picks an enforcer when the current one is gone). ActivateWorshipPosture switches citizens into a worship posture. AllegianceUpdate maintains a particle effect that shows the city's allegiance. UpdateArtifacts keeps an event artifact tied to the city's walls and reserves slots.
- What a mod could do: Put city citizens into a worship or protest posture; show a custom allegiance effect; spawn a scripted artifact at the city walls.
- Luau API suggested: `game.crowd.worship(cityId, bool); game.city.artifact(cityId, key)`
- Access: call, write-field. Value: low. Difficulty: medium.
- Data: Event artifact pointer at visualizer offset 0xa54; wall object via city slot 0x6c; citizen stimulus list.
- Trust: not checked against the source. UpdatePolice and worship targeting were not traced to their conditions. Several visualizer pointers are guessed from offsets. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityVisualizer::UpdatePolice | 0x00d581b0 | 0x00d58160 | exact | src/game/SPGonzago/SPCityVisualizer.cpp:5732 |
| SP::cCityVisualizer::ActivateWorshipPosture | 0x00d5d5b0 | 0x00d5d560 | partial | src/game/SPGonzago/SPCityVisualizer.cpp:7880 |
| SP::cCityVisualizer::AllegianceUpdate | 0x00d5d880 | 0x00d5d830 | complete-not-exact | src/game/SPGonzago/SPCityVisualizer.cpp:7884 |
| SP::cCityVisualizer::UpdateArtifacts | 0x00d5de40 | 0x00d5ddf0 | complete-not-exact | src/game/SPGonzago/SPCityVisualizer.cpp:7970 |

**Visualizer tick entry points**

- What the game does: OnTick is the per-frame update for the city visualizer. SpaceOnlyTick is the variant used in space mode. These call the update steps above.
- What a mod could do: Hook per-frame city crowd updates; run mod logic each frame while a city is visible.
- Luau API suggested: `ribosome.on('cityCrowd.tick', fn)`
- Access: hook, event. Value: low. Difficulty: hard.
- Data: Visualizer object (per city).
- Trust: not checked against the source. Per-frame hooks cost performance; not measured. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityVisualizer::OnTick | 0x00d5fb60 | 0x00d5fb10 | equivalent | src/game/SPGonzago/SPCityVisualizer.cpp:8287 |
| SP::cCityVisualizer::SpaceOnlyTick | 0x00d5e0c0 | 0x00d5e070 | complete-not-exact | src/game/SPGonzago/SPCityVisualizer.cpp:8073 |

**Citizen awareness check and befriended status**

- What the game does: CheckAwareness is the per-tick check that updates a citizen's tool interactions (UpdateCreatureToolInteractions walks a list of tool entries and checks their owner flag). IsBefriended is true for an avatar-species citizen when the player's relationship with the citizen's owner tribe is level 4 (befriended). For other species it asks the species relationship manager whether the resolved state is 6.
- What a mod could do: Read whether a citizen counts as befriended for a mod's own logic, or react to when a citizen becomes awake to the player.
- Luau API suggested: `game.citizen(c).isBefriended()`
- Access: call, read-field. Value: medium. Difficulty: easy.
- Data: relationship level 4 = befriended; species relation resolve value 6; owner tribe at +0x1014; avatar species check
- Trust: verified in code (functions read). The CheckAwareness name comes from the TSV, but the body shown is UpdateCreatureToolInteractions. The two names may be mismatched in the decompilation. Read from decompiled code only; not tested in game.
- Review note: Read IsBefriended: avatar-species citizens use relationship level 4 with the player tribe; others use species relationship == 6; also true if general flag bit 7 is set. CheckAwareness body is not the one named.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureCitizen::IsBefriended | 0x00c23da0 | 0x00c23f00 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:2644 |
| SP::cSPCreatureCitizen::CheckAwareness | 0x00c238b0 | 0x00c23a10 | equivalent | src/game/SPGonzago/SPCreatureCitizen.cpp:2489 |

**Bundle capacity per tool type**

- What the game does: GetBundleCapacity returns how many items a citizen can carry in a bundle for each tool type (1 to 4 read from float globals, 5 to 7 return fixed constants, anything else returns a base value). Bundle placement and position are computed from the citizen's grasping appendage and gate index (SetBundlePlacement, GetBundlePosition, ResetGateIndex).
- What a mod could do: Change how much a citizen can carry for a given tool, for a faster or slower economy, or change where a bundle sits on the body.
- Luau API suggested: `game.citizen(c).bundleCapacity(toolId); game.tuning.set('bundle.capacity.type1', n)`
- Access: call, read-field, write-field, tuning. Value: medium. Difficulty: easy.
- Data: tool-type hashes 0x48888fad (type 1), 0x0d4120fd (type 2), 0xbebd9b84 (type 3), 0x250bd2bd (type 4); globals g_15812D4 to g_15812E8 and g_146AA40 hold the capacities
- Trust: verified in code (functions read). Global float values are not decoded yet, so the actual numbers are unknown. Read from decompiled code only; not tested in game.
- Review note: Read GetBundleCapacity: tool types 1-4 add a per-species-index float array from property 0x158128c to a global; 5-7 are constants; global values not decoded.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureCitizen::GetBundleCapacity | 0x00c22560 | 0x00c226c0 | equivalent | src/game/SPGonzago/SPCreatureCitizen.cpp:1842 |
| SP::cSPCreatureCitizen::SetBundlePlacement | 0x00c22fc0 | 0x00c23120 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:2161 |
| SP::cSPCreatureCitizen::GetBundlePosition | 0x00c23110 | 0x00c23270 | equivalent | src/game/SPGonzago/SPCreatureCitizen.cpp:2196 |
| SP::cSPCreatureCitizen::ResetGateIndex | 0x00c227c0 | 0x00c22920 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:1903 |
| SP::cSPCreatureCitizen::SetGraspedEffectOffsets | 0x00c0de60 | 0x00c0dfc0 | complete-not-exact | src/game/SPGonzago/SPCreatureCitizen.cpp:1819 |

**Grow-up animation action for citizens**

- What the game does: GrowUp interrupts the creature's current animation with a grow-up animation ID, then clears its stimulus queue. Helpers in the same area decide whether a creature is idle or has a pending order by comparing its current state with its recorded state.
- What a mod could do: Trigger growth early, or react when a citizen grows up. A mod could add extra growth animations or checks.
- Luau API suggested: `game.creature(c).growUp(); ribosome.on('creature.grewUp', fn)`
- Access: call, event. Value: low. Difficulty: easy.
- Data: animation ID 0x3a79244 (grow-up); stimulus clear mask 0x200
- Trust: verified in code (functions read). The animation ID is a hash, so the animation name is not known. Read from decompiled code only; not tested in game.
- Review note: Read GrowUp (00da8150): it only calls InterruptAnimation(0x3a79244) and clears stimuli. Nothing here converts a juvenile into an adult, so the 'growing up' title and 'trigger growth early' use were overstated. It is a behavior-tree action.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureCitizen::GrowUp | 0x00da8150 | 0x00da80e0 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:4434 |
| IsIdle-like check (FUN_00da81f0) | 0x00da81f0 | 0x00da8180 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:4458 |
| SP::cSPCreatureCitizen::IsIdle | 0x00c24560 | 0x00c246c0 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:2958 |

**Max health for a citizen**

- What the game does: GetMaxHealthPoints scales the base max health by a state factor (a lower factor when the creature is not in the active state), and when the creature is a community leader or in a community it adds a bonus. It is the source of max health used by health bars and damage.
- What a mod could do: Change how much health a citizen has or how the leader bonus works, for a harder or easier combat or defense balance.
- Luau API suggested: `game.creature(c).maxHealth(); game.tuning.set('citizen.leaderBonus', x)`
- Access: call, write-field, tuning. Value: high. Difficulty: medium.
- Data: float globals DAT_01485720 (1.0f) and kOffStateFactor; field mFielda6c gate; community fields at 0x1010 and 0x1014
- Trust: verified in code (functions read). The base max value and the bonus size are not confirmed (some values are unresolved globals). Read from decompiled code only; not tested in game.
- Review note: Read GetMaxHealthPoints. Corrected: the leader term is a multiplication by global gF_0158121c (not an added bonus), applied only when mFielda6c is set and the citizen is leader of its community; base comes from a virtual call at vtable+0x7c; the off-state factor is a global. The function runs on a secondary base (self = this - 0x5a8) so the offsets 0x1010/0x1014 are relative to the primary object; the offset-dependent claims were checked only against this body. The ga_va 00c24f50 is as given.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureCitizen::GetMaxHealthPoints | 0x00c24df0 | 0x00c24f50 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:3226 |

**Giving a citizen an order (move, eat, battle, respond to illegal act)**

- What the game does: GiveOrder pushes a new order onto the citizen's order manager (after saving the first pending order), attaches parameters and a target, restarts its timer, and sets a flag for target orders. ForceOrdersUpdate refreshes pending orders. Voice lines (vox codes like vcode_go_eat, vcode_go_battle, vcode_resp_illegal, vsoc_get_tool_rack, vcode_select_gung_ho) are chosen by PlayBestVox from the citizen's current mood and task.
- What a mod could do: Assign a citizen a custom order from a script, or react to order changes. Voice line hooks would let a mod replace or add vox lines.
- Luau API suggested: `game.citizen(c).giveOrder(orderId, target); ribosome.on('citizen.orderGiven', fn)`
- Access: call, hook, message. Value: medium. Difficulty: medium.
- Data: vox codes: vsoc_get_tool_rack, vcode_go_eat, vcode_go_battle, vcode_resp_illegal, vcode_select_gung_ho, vcode_select_grumble, vcode_select, vcode_arrived, vcode_go_mot
- Trust: verified in code (functions read). Order IDs are hashes, and their meanings are only partly known. Read from decompiled code only; not tested in game.
- Review note: Read GiveOrder: pushes onto the order manager at this+0xb4c, copies the first pending order, sets params, restarts timer, stores target position. Order ids are hashes with unknown meanings, so a script cannot yet name valid orders. PlayBestVox and ForceOrdersUpdate not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureCitizen::GiveOrder | 0x00c275b0 | 0x00c27710 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:4088 |
| SP::cSPCreatureCitizen::ForceOrdersUpdate | 0x00c26450 | 0x00c265b0 | equivalent | src/game/SPGonzago/SPCreatureCitizen.cpp:3710 |
| SP::cSPCreatureCitizen::PlayBestVox | 0x00c22cb0 | 0x00c22e10 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:2064 |

**Specialized tool assignment and tool effects**

- What the game does: A citizen has a specialized tool slot (mSpecializedTool). SetSpecializedTool stores a tool effect index, and if it is 0 and the citizen is a leader, uses effect 0xb instead. Changing the effect clears the cached effect state. GetToolEffect and GetSpecializedToolClass map the tool to its effect and class. HasSpecializedTool and IsWaitingForTool report state. Tool use is triggered by an animation event (SetToolOnAnimEvent).
- What a mod could do: Give a citizen a specific tool (for example a custom farming or building tool) or read which tool a citizen is holding. Could be used to react when a citizen picks up or drops a tool.
- Luau API suggested: `game.citizen(c).setTool(toolId); ribosome.on('citizen.toolChanged', fn)`
- Access: call, read-field, write-field, event. Value: medium. Difficulty: medium.
- Data: fields mSpecializedTool (0x2e6e1b2, offset 0x102c), mSelectionGroup (0x2e6e1b0, 0xff4), mFavoredGrasperlikeAppendage (0x2e6e1b1, 0xfc4), mGrasperlikeAppendageForBundle (0x5f0d6f3, 0xfc8); effect index 0xb for leader default; anim event hook via 0x17f243b
- Trust: verified in code (functions read). Some tool IDs are hashes whose names are not recovered. Read from decompiled code only; not tested in game.
- Review note: Read SetSpecializedTool: stores index, forces 0xb for a leader when 0, clears cached effect state, calls TribeModeStrategy display update. Other functions in the list not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureCitizen::SetSpecializedTool | 0x00c279a0 | 0x00c27b00 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:4245 |
| SP::cSPCreatureCitizen::GetToolEffect | 0x00c235e0 | 0x00c23740 | equivalent | src/game/SPGonzago/SPCreatureCitizen.cpp:2378 |
| SP::cSPCreatureCitizen::GetSpecializedToolClass | 0x00c22dd0 | 0x00c22f30 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:2089 |
| SP::cSPCreatureCitizen::HasSpecializedTool | 0x00c236e0 | 0x00c23840 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:2425 |
| SP::cSPCreatureCitizen::IsWaitingForTool | 0x00c26380 | 0x00c264e0 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:3681 |
| SP::cSPCreatureCitizen::SetToolOnAnimEvent | 0x00c263e0 | 0x00c26540 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:3694 |
| SP::cSPCreatureCitizen::SetCurrentToolEffect | 0x00c24f40 | 0x00c250a0 | equivalent | src/game/SPGonzago/SPCreatureCitizen.cpp:3267 |
| SP::cSPCreatureCitizen::SetCurrentToolEffectFromSpecializedTool | 0x00c26310 | 0x00c26470 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:3665 |

**Citizen per-tick update and editor-visible record fields**

- What the game does: Update runs each tick for a citizen, and OnAddItem, GetMotiveEffectState and RemoveSelf handle inventory and state changes. The editor record (REC401) lists fields that the editor and save data use: selection group, favored grasping appendage, appendage for a bundle, specialized tool, affected-by-recruiting flag, owner city, owner tribe, and hit sphere.
- What a mod could do: Read a citizen's owner city and tribe, check whether it is affected by recruiting, or respond when an item is added to a citizen.
- Luau API suggested: `game.citizen(c).ownerTribe(); ribosome.on('citizen.addItem', fn)`
- Access: read-field, event, call. Value: medium. Difficulty: medium.
- Data: REC401 fields: mSelectionGroup 0x2e6e1b0, mFavoredGrasperlikeAppendage 0x2e6e1b1, mGrasperlikeAppendageForBundle 0x5f0d6f3, mSpecializedTool 0x2e6e1b2, mAffectedByRecruiting 0x2e6e1ab, mpOwnerCity 0x2e6e1ad, mpOwnerTribe 0x2e6e1af, mpHitSphere 0x6a814a9
- Trust: verified by name only (function bodies not read). Update is long and mixes many subsystems. Only a summary was read. Read from decompiled code only; not tested in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPCreatureCitizen::Update | 0x00c248d0 | 0x00c24a30 | equivalent | src/game/SPGonzago/SPCreatureCitizen.cpp:3082 |
| SP::cSPCreatureCitizen::OnAddItem | 0x00c24380 | 0x00c244e0 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:2874 |
| SP::cSPCreatureCitizen::RemoveSelf | 0x00c23570 | 0x00c236d0 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:2355 |
| SP::cSPCreatureCitizen::GetMotiveEffectState | 0x00c24480 | 0x00c245e0 | equivalent | src/game/SPGonzago/SPCreatureCitizen.cpp:2927 |
| $E401 | 0x01335fe0 | 0x01335fe0 | exact | src/game/SPGonzago/SPCreatureCitizen.cpp:4471 |

**Agent repair and destroy-when-damaged loop**

- What the game does: UpdateRepair runs each tick over the city's agents. If an agent's damage state is 2, it is destroyed unless its timer value is at most 30000 or it is special. Otherwise, when its health is below a per-agent threshold (field at +0x158), it gets a partial repair by a fixed fraction, and on alternate ticks an effect is spawned at its position. UpdateTimers and AdvanceFloatCounter drive timers.
- What a mod could do: Set how fast a city repairs its vehicles and turrets, or when they are scrapped. A mod could change the threshold per agent or the repair fraction.
- Luau API suggested: `game.city(id).setRepairFraction(0.1)`
- Access: call, read-field, write-field, tuning. Value: medium. Difficulty: medium.
- Data: Repair fraction constant kRepairFraction; per-agent threshold at +0x158; mField7f0 alternates ticks.
- Trust: verified in code (functions read). Partial in places (timers). The 30000 comparison is taken from code without a unit. Read from code only; not tried in game.
- Review note: UpdateRepair matches (damage state 2 destroys unless timer value <= 30000 or special; PartialRepair when a threshold compares to v058 (health); effect every other tick). Direction of the health compare is ambiguous. +0x158 threshold offset is a raw read in the body and not named.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAgentAction::UpdateRepair | 0x00be3ad0 | 0x00be3c20 | complete-not-exact | src/game/SPGonzago/SPCity.cpp:9552 |
| SP::cAgentAction::UpdateTimers | 0x00be3de0 | 0x00be3f30 | partial | src/game/SPGonzago/SPCity.cpp:9615 |

**City agent spawning, destroying and slot management**

- What the game does: cAgentAction manages the city's agents (vehicles and turrets placed in layout slots). SpawnAgent finds a free layout slot near a noun, reserves it, places the noun at the slot position and orients it to the planet surface (a special definition ID 0x18ea1eb gets a different orientation). DestroyAgent removes a noun from the noun manager and the agent list. DestroyAgentsOfType removes the first non-special agent of a given type. RemoveID, RemoveAgent and RemoveAgentAndFlag remove agents from the list.
- What a mod could do: Spawn a defensive vehicle or turret into a city layout slot, remove one by type, or count and react to agents. A mod could react to a spawn or destroy event.
- Luau API suggested: `game.city(id).spawnAgent(defId) ; game.city(id).destroyAgentsOfType(type) ; ribosome.on('city.agentDestroyed', fn)`
- Access: call, hook, event. Value: medium. Difficulty: medium.
- Data: Agent list mAgents340; layout circle mCircleA3ec; noun definition 0x18ea1eb; component mComponent120.
- Trust: verified in code (functions read). Dev name for 00be33e0 conflicts with the source (DestroyAgent); trust the source. SpawnAgent needs an existing noun, so a script must create the noun first. Offsets (mAgents340, mCircleA3ec) are header names. Not tried in game.
- Review note: SpawnAgent, RemoveAgent, DestroyAgent, DestroyAgentsOfType, RemoveID read. Source name for 00be33e0 is cAgentAction::DestroyAgent (it calls v000, NounManager()->RemoveNoun, RemoveAgent, v004), not cCity::RemoveBuilding; the dev name is wrong for this body. RemoveID edits a separate id array (mpIDs1e0), not the agent list; RemoveAgent/RemoveAgentAndFlag edit mAgents340. SpawnAgent takes a noun (not a def id) and reserves the nearest layout slot via mCircleA3ec.FindSlot(noun position), then sets position and surface orientation. That the agents are vehicles/turrets is not shown in these bodies.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cAgentAction::SpawnAgent | 0x00be3500 | 0x00be3650 | complete-not-exact | src/game/SPGonzago/SPCity.cpp:9402 |
| SP::cCity::RemoveBuilding | 0x00be33e0 | 0x00be3530 | exact | src/game/SPGonzago/SPCity.cpp:9357 |
| SP::cAgentAction::DestroyAgentsOfType | 0x00be3420 | 0x00be3570 | exact | src/game/SPGonzago/SPCity.cpp:9368 |
| SP::cAgentAction::RemoveAgent | 0x00be3350 | 0x00be34a0 | exact | src/game/SPGonzago/SPCity.cpp:9330 |
| SP::cAgentAction::RemoveID | 0x00be3230 | 0x00be3380 | exact | src/game/SPGonzago/SPCity.cpp:9282 |

### Civilization-stage interface and menus

The HUD, minimap, pie menus, meters and the vehicle selection interface.

**Hide or show the civ-stage HUD**

- What the game does: SetGlobalUIVisibility sets the visibility of the global UI for the city input strategy. Sister functions handle ending selection and restoring the community editor or shopping view.
- What a mod could do: Hide the civ HUD for cinematics or screenshots; restore it after a mod scene.
- Luau API suggested: `game.ui.setCivHudVisible(bool)`
- Access: call. Value: medium. Difficulty: easy.
- Data: Single visible flag argument.
- Trust: verified in code (functions read). Does nothing outside civ mode. Name FUN_00cf1500 for the body. Not tried in game.
- Review note: SetGlobalUIVisibility only acts when the current game mode is 0x01654c04 (civ mode); the finding omitted this. Sister functions not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityInputStrategy::SetGlobalUIVisibility | 0x00cf1500 | 0x00cf1660 | exact | src/game/SPGonzago/SPCityInputStrategy.cpp:1366 |

**Posting feedback to the event log**

- What the game does: cCivModeStrategy::PostFeedbackEvent looks up the civ reference table entry for the given civ, then posts an event ID with a group, position, colour, mode and player ID to the UI event log.
- What a mod could do: Post a custom message into the game's event log (for example a mod notification with a position on the map).
- Luau API suggested: `game.ui.postEventLog({id, group, position, color, mode, player})`
- Access: call. Value: medium. Difficulty: easy.
- Data: Event log singleton (EventLog 0x00b3d3e0); post function 0x00dd8640; civ reference table global 0x0169d3c8.
- Trust: not checked against the source. Event IDs are numeric and their meanings were not traced. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivModeStrategy::PostFeedbackEvent | 0x00cf9040 | 0x00cf91a0 | exact | match/slices/s00cf9040/s00cf9040.cpp |

**Minimap city icon and resource node icons**

- What the game does: UpdateMinimapCityIcon updates a city's minimap icon. AddResourceNodes adds resource node entries to the city UI. AddOrUpdateNodeIcon creates or updates one node icon. Init sets up the strategy's window and layout.
- What a mod could do: Show a custom icon or node on the city minimap or resource list.
- Luau API suggested: `game.ui.addMinimapIcon(obj, icon)`
- Access: call. Value: low. Difficulty: medium.
- Data: Layout name L"PosseItemCivIcon" and layout id 0x40464100 used by the posse icon layout.
- Trust: not checked against the source. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityDisplayStrategy::UpdateMinimapCityIcon | 0x00ae4ec0 | 0x00ae4e40 | equivalent | src/game/SPGonzago/SPCityDisplayStrategy.cpp:1158 |
| SP::cCityDisplayStrategy::AddResourceNodes | 0x00b8bba0 | 0x00b8bcf0 | equivalent | src/game/SPGonzago/SPCityDisplayStrategy.cpp:1208 |
| SP::AddOrUpdateNodeIcon | 0x00ce8f70 | 0x00ce90f0 | exact | src/game/SPGonzago/SPCityDisplayStrategy.cpp:1520 |
| SP::cCityDisplayStrategy::Init | 0x00cea090 | 0x00cea210 | exact | src/game/SPGonzago/SPCityDisplayStrategy.cpp:2098 |

**Vehicle posse selection, vehicle task and superweapon click**

- What the game does: HandleMessage (city display strategy) handles message ids 0x3deb129 and 0x3deb12a: it finds the posse entry whose key matches the message key, toggles a flag on the vehicle's state and highlight, updates the terrain cursor, and refreshes the civ UI. SetVehicleTask and RefreshPosseLayout update the posse UI. SuperweaponClick plays the per-mode visual effect for the current mode at a surface position (effect ids per mode in a table) and sets the reticle flags. NoteVehicleAdded and NoteVehicleDestroyed keep the posse maps in step.
- What a mod could do: React to a vehicle being added or destroyed, set a vehicle's task from a script, or change the superweapon click effect per mode.
- Luau API suggested: `ribosome.on('vehicle.added', fn) ; game.vehicles.setTask(v, task)`
- Access: message, event, call, hook. Value: medium. Difficulty: medium.
- Data: Message ids 0x3deb129 (toggle posse highlight) and 0x3deb12a (posse select); mode effect tables kModeVisualEffectIds and kModeReticleEffectIds (12 entries each); per-mode flags kModeErrorReticleFlags.
- Trust: not checked against the source. NoteVehicleAdded has no line number in the TSV or in the source comments I read; the posse map logic is only partly read. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityDisplayStrategy::HandleMessage | 0x00ce9920 | 0x00ce9aa0 | complete-not-exact | src/game/SPGonzago/SPCityDisplayStrategy.cpp:1846 |
| SP::cCityDisplayStrategy::SetVehicleTask | 0x00ce9460 | 0x00ce95e0 | exact | src/game/SPGonzago/SPCityDisplayStrategy.cpp:1661 |
| SP::cCityDisplayStrategy::SuperweaponClick | 0x00cea6f0 | 0x00cea870 | exact | src/game/SPGonzago/SPCityDisplayStrategy.cpp:2263 |
| SP::cCityDisplayStrategy::NoteVehicleDestroyed | 0x00ceae70 | 0x00ceaff0 | partial | src/game/SPGonzago/SPCityDisplayStrategy.cpp:2505 |
| SP::cCityDisplayStrategy::NoteVehicleAdded | 0x00ceb430 | 0x00ceb5b0 | equivalent | - |

**City pie menus: NPC, city hall, vehicle-vs-city and commodity menus**

- What the game does: PrepareCityNPCPieMenu adds pie entries such as Contact, Buy City, Give Gift, Give Vehicle and an option string keyed by the NPC's state. PrepareCityHallPieMenu and PrepareVehicleVsCityMenu build the city hall and vehicle-vs-city menus with color-coded entries. ShowMenu dispatches on a menu index (for example 6 selects a vehicle action). PrepareCommodityNodeMenu builds the menu for a resource node. Menu strings are built with the cString helper and the ids of items are numeric.
- What a mod could do: Add a custom pie-menu entry to a city or NPC, change which options appear, or hide options by state. A mod could add a new action (for example a gift or contact variant) that calls back into game code.
- Luau API suggested: `ribosome.ui.addPieItem('city', {label, id, onSelect}) (needs a hook point)`
- Access: hook, call, event. Value: medium. Difficulty: hard.
- Data: Menu entry ids such as 0x46ee610 (Contact), 0x51b4174 (Give Gift), 0x37e95bb (buy/give group), 0x51b40a4 (city hall entry); string keys 0xbeb528cb with resource keys 0x4d29b0c, 0x4d194fe, 0x52ecbe1. Titles are in the source as "!!!Contact", "!!!Give Gift", "!!!Buy City".
- Trust: not checked against the source. Menu entries are built by hand with numeric ids; a mod adding entries would need the click handler, which is not in this batch. Strings starting "!!!" look like placeholders. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityInputStrategy::PrepareCityNPCPieMenu | 0x00ce8160 | 0x00ce82e0 | exact | src/game/SPGonzago/SPCityCivGameMenus.cpp:112 |
| SP::cCityInputStrategy::PrepareCityHallPieMenu | 0x00ce87c0 | 0x00ce8940 | equivalent | src/game/SPGonzago/SPCityCivGameMenus.cpp:302 |
| SP::cCityInputStrategy::PrepareVehicleVsCityMenu | 0x00ce8370 | 0x00ce84f0 | equivalent | src/game/SPGonzago/SPCityCivGameMenus.cpp:180 |
| SP::cCityInputStrategy::ShowMenu | 0x00ce8ab0 | 0x00ce8c30 | equivalent | src/game/SPGonzago/SPCityCivGameMenus.cpp:385 |
| SP::cCityInputStrategy::PrepareCommodityNodeMenu | 0x00b7d2e0 | 0x00b7d430 | exact | src/game/SPGonzago/SPCityCivGameMenus.cpp:84 |

**Loyalty meter visibility rules and range**

- What the game does: cSPUILoyaltyMeter::Update, on message type 0xc, decides whether the meter shows. It shows when the linked object reports IsAvailable, or the comm manager is active, or the mission panel should show, or a modal window is open, or the trigger manager is blocking, or the mode is civ mode A. In civ mode B it also shows when the selected city is blocked. SetRange(low, high) and SetModel(model, extra) set the display range and model. UpdateRollover places the rollover next to a target window.
- What a mod could do: Change when the meter appears (for example always on, or only in a given mode). Set the display range. Read the blocked-city condition that drives the meter.
- Luau API suggested: `ui.meters.loyalty.setRange(lo, hi) / ribosome.hook('cSPUILoyaltyMeter::Update', fn)`
- Access: call, hook, read-field. Value: medium. Difficulty: medium.
- Data: Message type 0xc. Meter object key kMeterObjectKey on the linked object. Modes kModeCivA and kModeCivB. Range set as floats low and high.
- Trust: not checked against the source. Read from the decompiled C++ only; not tested in the game. The meter name 'loyalty' comes from the class name. Its meaning for each object type is not confirmed here.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUILoyaltyMeter::Update | 0x00e06b20 | 0x00e06b00 | equivalent | src/game/SPGonzago/SPUIHealthBar.cpp:746 |
| cSPUILoyaltyMeter::SetRange | 0x00e06730 | 0x00e06710 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:592 |
| cSPUILoyaltyMeter::SetModel | 0x00e06710 | 0x00e066f0 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:584 |
| cSPUILoyaltyMeter_s00e0_7850::UpdateRollover | 0x00e07850 | 0x00e07830 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:923 |
| cSPUILoyaltyMeter_s00e0_6d90::Show | 0x00e07950 | 0x00e07930 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:958 |
| cSPUILoyaltyMeter_s00e0_6d90::Hide | 0x00e07990 | 0x00e07970 | exact | src/game/SPGonzago/SPUIHealthBar.cpp:971 |

**Setting stance on the selected vehicles**

- What the game does: SelectStance reads the current terrain cursor selection (SP_GetGameTerrainCursor()->GetSelection) and calls SetStance(nStance, false) on every selected object that is a vehicle (AsVehicle). SyncStanceWithSelection refreshes the stance UI to match the current selection.
- What a mod could do: Set stance for a group of units from a script. Read the stance of the selection. React to a stance change in the UI.
- Luau API suggested: `game.selection.setStance(n) / game.selection.stance()`
- Access: call, hook. Value: medium. Difficulty: easy.
- Data: Stance value is an int32 passed straight to SetStance; the bool argument is false. Selection comes from the terrain cursor.
- Trust: verified in code (functions read). Read from the decompiled C++ only; not tested in the game. The stance integer values are not named in this batch. The selection is taken from the terrain cursor, so a script would need to drive the same cursor state.
- Review note: SelectStance and SyncStanceWithSelection read: matches. The decompile calls SetStance without a null check on the vehicle.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPUIGlobalUICiv::SelectStance | 0x00e05870 | 0x00e05850 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2758 |
| SP::cSPUIGlobalUICiv::SyncStanceWithSelection | 0x00e05930 | 0x00e05910 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2776 |

**Civ conversion bar and capture effects**

- What the game does: UpdateLoyaltyBar creates or removes the civ conversion meter (named CivConversionBar) on the city, linked to the city hall. UpdateSpaceCaptureEffects (dev name, in space mode) updates capture visuals for buildings.
- What a mod could do: Show or hide the conversion bar; read the city's conversion progress through the meter source.
- Luau API suggested: `game.ui.conversionBar(cityId, visible)`
- Access: call, read-field. Value: low. Difficulty: medium.
- Data: Meter name CivConversionBar, meter init hashes 0x3ffb28c, 0x4d428c1, 0xe9f70df9; city hall sub-object call 0x1186577.
- Trust: not checked against the source. Meter source meaning inferred. Not tested in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityFeedbackView::UpdateLoyaltyBar | 0x00e88c30 | 0x00e88c10 | exact | src/game/SPGonzago/SPCityViews.cpp:2133 |

**Civic hall rollover: primary population group and specialty icon**

- What the game does: cSPUIRolloverCivCityHall::SetPrimaryPopulationGroupId sets the primary group key and its colour, updates a tree of groups (sets counters on found and other nodes), and shades a child window. read_properties reads property list 0x5c770db7 and key 0x1b53f12 to get a value (mValueA0). SetSpecialtyIcon sets the specialty icon. calculate_layout sizes the hall rollover.
- What a mod could do: Change the primary population group shown on the hall rollover. Set a custom specialty icon. Read the value used for the hall display.
- Luau API suggested: `city.hall.setPrimaryGroup(groupId) / city.hall.setSpecialtyIcon(icon)`
- Access: read-field, write-field, call. Value: low. Difficulty: easy.
- Data: Property list 0x5c770db7 with key 0x1b53f12 (type 9 integer). Child window IDs 0x2cf324c and 0xeeee8218. Specialty icon ID from the call.
- Trust: verified in code (functions read). Read from the decompiled C++ only; not tested in the game. The meaning of mValueA0 and the group tree is partly inferred.
- Review note: Read SetPrimaryPopulationGroupId: sets key, updates a tree, shades a child window colour. Presentation only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPUIRolloverCivCityHall::SetPrimaryPopulationGroupId | 0x00e2ab10 | 0x00e2aae0 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1085 |
| cSPUIRolloverCivCityHall::read_properties | 0x00e2acc0 | 0x00e2ac90 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1111 |
| cSPUIRolloverCivCityHall::SetSpecialtyIcon | 0x00e2a7b0 | 0x00e2a780 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1013 |
| cSPUIRolloverCivCityHall::calculate_layout | 0x00e2a920 | 0x00e2a8f0 | exact | src/game/SPGonzago/SPUIRolloverCivCity.cpp:1053 |

**Ability icon lists and vehicle ability sorting**

- What the game does: VehicleAbilities is built from a vehicle key and an ability list property, with a type key and model type. It fills the ability list only when the property ID is set, and can show stats. SortAbilities sorts the ability icons in place by their category rank, using a category map.
- What a mod could do: Read which abilities a vehicle has, or change the ordering or category of ability icons.
- Luau API suggested: `game.vehicle.abilities(vehicleKey)`
- Access: read-field, write-field. Value: low. Difficulty: easy.
- Data: Type key typeID 0x510a95b, group 0x40464100 (vehicle ability type). Ability list property ID passed in at construction.
- Trust: verified by name only (function bodies not read). Sort is a bubble-style pass over the icon list; ordering uses category ranks. Not tested in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorVehicleAbilities::cSPEditorVehicleAbilities | 0x0059f030 | 0x0059f010 | equivalent | src/game/SPEditors/SPEditorBlockAbilities.cpp:1146 |
| SP::cSPEditorBlockAbilities::SortAbilities | 0x0059f7c0 | 0x0059f7b0 | equivalent | src/game/SPEditors/SPEditorBlockAbilities.cpp:1221 |
| VehicleAbilities::VehicleAbilities(int) | 0x0059f9e0 | 0x0059f9d0 | exact | src/game/SPEditors/SPEditorBlockAbilities.cpp:1282 |

**Vehicle ability tray and verb icon trays**

- What the game does: cSPEditorVehicleAbilities stores the vehicle key and model type. AbilityLayoutData lays out the ability icons for the vehicle. VehicleTray updates its icons (easing towards target values at a rate of 6.5 per second) and lays them out. InitTrays builds the verb icon trays from a property list.
- What a mod could do: Set which vehicle or model type the ability tray shows. Change the icon list or layout for mod vehicles.
- Luau API suggested: `editor.vehicleTray.setVehicle(key, modelType)`
- Access: call, write-field, hook. Value: medium. Difficulty: medium.
- Data: SetVehicle takes a resource key and a model-type integer. Easing factor 6.5. Verb icon rollover text key L"RolloverVerbIcon" (0x40464100).
- Trust: verified by name only (function bodies not read). The ability list comes from the vehicle's property list, not checked here. Not tested in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPEditorVehicleAbilities::SetVehicle | 0x0059ece0 | 0x0059ecc0 | exact | src/game/SPEditors/_at_0059e360.cpp:273 |
| AbilityLayoutData::LayoutAbilities | 0x005e0930 | 0x005e0970 | exact | src/game/SPEditors/_at_005e0000.cpp:1598 |
| VehicleTray::Update | 0x005e0e80 | 0x005e0ec0 | exact | src/game/SPEditors/_at_005e0000.cpp:1722 |
| VehicleTray::SetList | 0x005e1020 | 0x005e1060 | exact | src/game/SPEditors/_at_005e0000.cpp:1751 |
| VehicleTray::Layout | 0x005e12c0 | 0x005e1300 | exact | src/game/SPEditors/_at_005e0000.cpp:1784 |
| SP::cSPVerbTrayCollection::InitTrays | 0x005e16c0 | 0x005e1700 | equivalent | src/game/SPEditors/_at_005e0000.cpp:1852 |
| SP::cSPVerbTrayCollection::InitTrays | 0x00605f90 | 0x00606000 | exact | src/game/SPEditors/SPVerbTrayCollection.cpp:571 |

### Superweapons

Vehicle and city superweapon buttons and cooldowns.

**Superweapon button mapping, click handling and cooldown display**

- What the game does: GetSuperweaponKind maps a superweapon button ID to an internal weapon kind. For the civ-level button (0x5a55b40) it switches on a player civ value from FUN_00bf0f40 (0 -> kind 2, 1 -> kind 8, 2 -> kind 5). For the three other buttons it scans the models of the current terrain sphere (mnModel0..2), gets each model's RW type kind via GetRwTypeKind, and matches it to a button (kinds 0/6/11 -> 0x5a55b20, 1/4/7 -> 0x5a55b30, 3/9/10 -> 0x5a55b10). SuperweaponClick selects the weapon on the city-input strategy the first time it is clicked (FUN_00cf1be0(kind)); a second click on the already-selected weapon executes message 0x1b. DrawSuperweaponCooldown checks SuperweaponOnCooldown(kind) and would draw a cooldown arc, but the arc ratio is multiplied by 0.0f, so the cooldown arc is effectively disabled in this code.
- What a mod could do: Read which superweapon a planet or civ can use (kind number per button). Trigger a superweapon from script by replaying the click path. Hook SuperweaponClick to add a confirmation or change the selection rules. Restore or redesign the cooldown arc, which the code has stubbed out.
- Luau API suggested: `game.superweapons.kindFor(buttonId) / game.civ.superweaponOnCooldown(kind) / ribosome.on('superweapon.selected', fn) / ribosome.hook('cSPUIGlobalUICiv::SuperweaponClick', fn)`
- Access: call, hook, read-field. Value: medium. Difficulty: medium.
- Data: Button IDs 0x5a55b40, 0x5a55b20, 0x5a55b30, 0x5a55b10. Message 0x1b via CivModeStrategy ExecuteMessage. Civ calls SuperweaponOnCooldown(kind) and GetSuperweaponCooldown(kind). Weapon kinds are plain integers (2, 5, 8 and the model kinds) with no names in this code.
- Trust: verified in code (functions read). Read from code only. Kind integers have no names. The 0.0f multiply is in the shipped code, so a hook on DrawSuperweaponCooldown could re-enable the arc. Hook thiscall/stdcall conventions vary (DrawSuperweaponCooldown is stdcall).
- Review note: Read GetSuperweaponKind, SuperweaponClick, DrawSuperweaponCooldown, SyncSuperweaponButton. All claims match including the cooldown arc ratio being multiplied by 0.0f. FUN_00bf0f40 (a three-way civ value 0 to 2) is the same function used as 'government type' in the tribute table; it is probably the civ's three-way type, not named in code. SyncSuperweaponButton also hides the button when kind is -1 and highlights the selected weapon.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| GetSuperweaponKind | 0x00e053c0 | 0x00e053a0 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2627 |
| SP::cSPUIGlobalUICiv::SuperweaponClick | 0x00e05530 | 0x00e05510 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2669 |
| DrawSuperweaponCooldown | 0x00e05590 | 0x00e05570 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2683 |
| cSPUIGlobalUICiv::SyncSuperweaponButton | 0x00e060c0 | 0x00e060a0 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2887 |

**Superweapon cooldowns**

- What the game does: Each civ keeps a cooldown timer per superweapon slot. SuperweaponOnCooldown is true while the timer has not reached the tool's duration. GetSuperweaponCooldown returns elapsed/total in 0 to 1 (0 when not cooling down). Duration comes from the space tool data for that slot.
- What a mod could do: Show a cooldown bar for a superweapon, reset or shorten cooldowns, or block a weapon until a mod condition holds.
- Luau API suggested: `game.civ.superweaponCooldown(civId, slot) read 0..1; game.civ.resetSuperweapon(civId, slot)`
- Access: read-field, call, write-field. Value: medium. Difficulty: easy.
- Data: mSuperweaponCooldown[] timers (cSPTimer), mpField470[] tool-data pointers; duration via SPSpaceToolData FUN_0104bde0.
- Trust: verified in code (functions read). Writing the timer directly was not traced. Slot numbering is the array index. Not tested in game.
- Review note: Both read: matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivilization::SuperweaponOnCooldown | 0x00bf1790 | 0x00bf18d0 | equivalent | src/game/SPGonzago/SPCivilization.cpp:1360 |
| cCivilization::GetSuperweaponCooldown | 0x00bf17f0 | 0x00bf1930 | equivalent | src/game/SPGonzago/SPCivilization.cpp:1371 |

### Vehicles: damage, lifecycle and state

The vehicle object itself: creation, destruction, damage, flags, weapons and presentation.

**Vehicle damage entry point (TakeDamage override) and hostile list (Ribosome already has this in part: combat hit events with changeable damage; the review note says to check them first)**

- What the game does: 00cab550 is cVehicle's override of cCombatant::TakeDamage (damage, attacker political id, type, direction, attacker). UpdateHostiles prunes the hostile list; UpdateNeighborCache and NotifyInvalidArea keep neighbour data. See the review note for the modes it handles.
- What a mod could do: Change damage taken by a vehicle, or find out who is hostile to a unit.
- Luau API suggested: `ribosome.hook('vehicle.takeHit', fn(vehicle, amount) -> amount)`
- Access: hook. Value: high. Difficulty: medium.
- Trust: verified in code (functions read). TakeHit is the most important hook point here, and its full argument list is not traced. Code reading only; not tried in game.
- Review note: Corrected: 00cab550 is cVehicle's override of cCombatant::TakeDamage(damage, attackerPoliticalId, type, dir, attacker), found in slice s00cab550, on the combatant sub-object at vehicle+0x508 (veh = this-0x508); the dev name 'TakeHit' is a callee. In mode kGameModeA it calls TakeHit, plays an idle animation and calls DestroyVehicle when the damage state reaches 2; otherwise handles types 0xf, 0xe, 4 and records fought-enemy events 0x526e501/0x526e504 for the relationship manager. UpdateHostiles (00cabe70) prunes destroyed or 0x17f243b-flagged targets. This is a strong hook point for changing damage; ribosome's existing combat hit events may already cover it, which should be checked first.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::TakeHit | 0x00cab550 | 0x00cab6f0 | equivalent | - |
| SP::cVehicle::UpdateHostiles | 0x00cabe70 | 0x00cac010 | equivalent | - |
| SP::cVehicle::UpdateNeighborCache | 0x00cacf40 | 0x00cad0e0 | equivalent | src/game/SPGonzago/SPVehicle.cpp:6464 |
| SP::cVehicle::NotifyInvalidArea | 0x00cac360 | 0x00cac500 | equivalent | - |

**Vehicle create, init, shutdown, destroy and disband**

- What the game does: The constructor and destructor run on vehicle creation and deletion. Init and Shutdown set up and tear down the object. DestroyVehicle and DisbandUnit remove a vehicle from the world, and RemoveVehicles removes a group from the list.
- What a mod could do: Run code when a vehicle is spawned or destroyed, or disband a unit on command.
- Luau API suggested: `ribosome.on('vehicle.created', fn) / ('vehicle.destroyed', fn); vehicle.disband()`
- Access: event. Value: high. Difficulty: medium.
- Trust: verified by name only (function bodies not read). No explicit event hook is visible in this batch; the events would need a hook on Init or DestroyVehicle. Code reading only; not tried in game.
- Review note: Source bodies for Shutdown (00caa1c0) and DestroyVehicle (00caa360) are empty stubs in the decomp (not reliable). The slice for TakeDamage calls veh->DestroyVehicle(true, id) when the damage state reaches 2, so DestroyVehicle is a real call; RemoveVehicles was read and drains a deferred removal list. Constructor and Init judged from names.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::cVehicle | 0x00ca78a0 | 0x00ca7a30 | complete-not-exact | src/game/SPGonzago/SPVehicle.cpp:5783 |
| SP::cVehicle::~cVehicle | 0x00ca7ef0 | 0x00ca8080 | exact | src/game/SPGonzago/SPVehicle.cpp:5921 |
| SP::cVehicle::Init | 0x00ca6630 | 0x00ca67c0 | equivalent | - |
| SP::cVehicle::Shutdown | 0x00caa1c0 | 0x00caa360 | exact | src/game/SPGonzago/SPVehicle.cpp:6454 |
| SP::cVehicle::DestroyVehicle | 0x00caa360 | 0x00caa500 | equivalent | src/game/SPGonzago/SPVehicle.cpp:6459 |
| SP::cVehicle::DisbandUnit | 0x00caa610 | 0x00caa7b0 | equivalent | - |
| SP::RemoveVehicles | 0x00dc6a20 | 0x00dc69b0 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3007 |

**Read vehicle health as a fraction, scaled by civilization**

- What the game does: GetHealthFraction takes current combatant value over the combatant's fraction, clamps it to 0..1, multiplies by a civilization-specific factor from cCivilization, and halves the result.
- What a mod could do: Show a true health bar or threshold alert for vehicles, or compare vehicle strength across civilizations.
- Luau API suggested: `vehicle.healthFraction()`
- Access: call. Value: medium. Difficulty: easy.
- Data: mCombatant.mValue, mCombatant.GetFraction(), civilization factor FUN_00bf2170(mFieldB20, mFieldB1c)
- Trust: verified in code (functions read). The civ factor's exact meaning is inferred from the name only. Code reading only; not tried in game.
- Review note: Read GetHealthFraction: value / GetFraction, clamped 0..1, times a civ-specific factor (FUN_00bf2170 of two vehicle fields), times 0.5. Matches.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cVehicle::GetHealthFraction | 0x00c9e7c0 | 0x00c9e950 | exact | src/game/SPGonzago/SPVehicle.cpp:3242 |

**Civilization damage-state flag when a vehicle drops below a threshold**

- What the game does: In civ mode, if a vehicle is on the move and its health percentage falls to or below kModeScaleA while still above zero, it sets a flag (mField430) on the player's civilization.
- What a mod could do: React when the player's ships or vehicles get badly hurt, using the same flag the game sets.
- Luau API suggested: `ribosome.on('vehicle.damaged_state', fn)`
- Access: read-field. Value: low. Difficulty: medium.
- Data: kModeScaleA at 0x01474900; civ field mField430; mode check against kCivMode
- Trust: verified in code (functions read). What mField430 gates downstream is not traced here. Code reading only; not tried in game.
- Review note: Read UpdateDamageState: civ mode only; if health percent <= kModeScaleA and > 0 sets player civilization field 0x430 to 1.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::UpdateHints | 0x00c9e700 | 0x00c9e890 | exact | src/game/SPGonzago/SPVehicle.cpp:3212 |

**Angry crowd attack start and end events**

- What the game does: ContinueAngryCrowdAttack restarts a timer and pushes event 0x1a onto the vehicle's event queue, or only if the timer is already running when force is false. EndAngryCrowdAttack stops the timer and pushes event 0x1b.
- What a mod could do: Trigger or react to an angry-crowd attack on a city or vehicle, for example to start a scripted reaction when the crowd turns on the player.
- Luau API suggested: `ribosome.on('vehicle.angryCrowd.start', fn) / '...end'`
- Access: event. Value: medium. Difficulty: medium.
- Data: Event ids 0x1a (start/continue) and 0x1b (end); timer mTimerBF8; queue mEvents
- Trust: verified in code (functions read). The queue is drained by PopEvent, which is equivalent but not exact. Whether 0x1a and 0x1b are seen by listeners outside the vehicle is not traced. Code reading only; not tried in game.
- Review note: Read: Continue pushes event 0x1a after restarting the timer if running or forced; End stops timer and pushes 0x1b.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::ContinueAngryCrowdAttack | 0x00ca8120 | 0x00ca82b0 | exact | src/game/SPGonzago/SPVehicle.cpp:6004 |
| SP::cVehicle::EndAngryCrowdAttack | 0x00ca8180 | 0x00ca8310 | exact | src/game/SPGonzago/SPVehicle.cpp:6013 |
| SP::cVehicle::PopEvent | 0x00ca6f70 | 0x00ca7100 | equivalent | src/game/SPGonzago/SPVehicle.cpp:5460 |

**Drone and eye-candy flags on a vehicle**

- What the game does: SetDrone sets a drone byte and bit 0x40 in the view flags. SetJustEyeCandy sets bit 0x80 in the same flags. Both are plain setters.
- What a mod could do: Mark a vehicle as a non-interactive decoration, or as a drone, from script.
- Luau API suggested: `vehicle.setDrone(bool); vehicle.setEyeCandy(bool)`
- Access: write-field. Value: low. Difficulty: easy.
- Data: mFieldBCE (drone byte), mpFieldAF0->mFlagsView.mFlags bits 0x40 and 0x80
- Trust: verified in code (functions read). The gameplay effect of drone vs eye-candy flags is not traced. Code reading only; not tried in game.
- Review note: Read SetDrone (flag 0x40 on attachment at AF0, field BCE) and SetJustEyeCandy (flag 0x80).

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::SetDrone | 0x00c9ec80 | 0x00c9ee10 | exact | src/game/SPGonzago/SPVehicle.cpp:3369 |
| SP::cVehicle::SetJustEyeCandy | 0x00c9ecb0 | 0x00c9ee40 | exact | src/game/SPGonzago/SPVehicle.cpp:3379 |

**Vehicle end-of-order and mode state (flags)**

- What the game does: SetBTEndInfo records why an order ended (see the outcome-log finding). SetNextGroupId and SetGroupId set a vehicle's group id. SetTimer and ConsumeTimer manage a timer value on the vehicle.
- What a mod could do: Read or set a unit's group id or timer from script.
- Luau API suggested: `vehicle.groupId; vehicle.timer`
- Access: write-field. Value: low. Difficulty: easy.
- Data: Timer fields mFieldD28 and mFieldD24
- Trust: verified by name only (function bodies not read). Dev name and body disagree for 00c9ee30; the body is trusted. Field meanings not confirmed. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::SetNextGroupId | 0x00c9ee30 | 0x00c9efc0 | exact | src/game/SPGonzago/SPVehicle.cpp:3429 |
| SP::cVehicle::SetGroupId | 0x00c9ee20 | 0x00c9efb0 | exact | match/synth/thiscall_field_setter.cpp |
| cVehicle::ConsumeTimer | 0x00c9ee50 | 0x00c9efe0 | exact | src/game/SPGonzago/SPVehicle.cpp:3436 |

**Posse state flags reported to the civ manager**

- What the game does: In civ mode, UpdatePosseState builds a flags value: bit 1 if one loco flag is set, bit 2 if the combatant or loco reports a second state. If the flags changed, it stores them and calls the civ-manager update with the vehicle, a changed flag and the flags value.
- What a mod could do: React to a vehicle joining or leaving a posse, or read its posse status each update.
- Luau API suggested: `ribosome.on('vehicle.posse.changed', fn(vehicle, flags))`
- Access: hook. Value: medium. Difficulty: medium.
- Data: mFlagsC38, civ-manager update function FUN_00cf8d60
- Trust: verified by name only (function bodies not read). The posse meaning of each bit is inferred, not confirmed. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::UpdatePosseState | 0x00c9f5c0 | 0x00c9f750 | exact | src/game/SPGonzago/SPVehicle.cpp:3713 |

**Vehicle color lookup**

- What the game does: GetColor reads the vehicle's color from its owning civilization or tribe data.
- What a mod could do: Read or re-tint a vehicle's color, for example to match a mod civilization.
- Luau API suggested: `vehicle.color()`
- Access: call. Value: low. Difficulty: easy.
- Trust: verified by name only (function bodies not read). Source of the color value not fully traced. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::GetColor | 0x00c9f650 | 0x00c9f7e0 | exact | src/game/SPGonzago/SPVehicle.cpp:3731 |

**Vehicle serialization, saved fields and type tables by hash**

- What the game does: Write and Read save and load the vehicle, with a type tag, the base data, the combatant and the loco, and a var-list serializer. WriteAsText writes a text dump. A field table lists saved fields by name.
- What a mod could do: Read the saved fields of a vehicle, or add a mod field, by extending the same table.
- Luau API suggested: `ribosome.save.vehicleFields(vehicle)`
- Access: read-field. Value: medium. Difficulty: hard.
- Data: Saved field names: mWaterStatus, mpTarget, mAction, mMovePoint, mPlayerID, mTool. Vehicle type tag 0x0137e8e0. Serialization table gVehicleSerializationFields at 0x0157cac8
- Trust: verified by name only (function bodies not read). Field names come from a descriptor table; their exact types are not confirmed. Adding fields to saves is risky without testing. Code reading only; not tried in game.
- Review note: Merged with the vehicle type tables finding (same function 01357d00). Not read in detail.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::Write | 0x00c9e9e0 | 0x00c9eb70 | exact | src/game/SPGonzago/SPVehicle.cpp:3293 |
| SP::cVehicle::Read | 0x00ca3660 | 0x00ca37f0 | exact | src/game/SPGonzago/SPVehicle.cpp:5133 |
| cVehicle::WriteAsText | 0x00c9e760 | 0x00c9e8f0 | exact | src/game/SPGonzago/SPVehicle.cpp:3225 |
| $E607 | 0x01357d00 | 0x01357d00 | exact | src/game/SPGonzago/SPVehicle.cpp:7423 |

**Mode radius, area and radius lookup tables**

- What the game does: GetModeRadius returns a radius from one of three float constants depending on carrier type and current mode (mode 7 and game-mode checks pick between them). GetArea is the square of a size field times kAreaScale. RadiusTableValue picks a value from kRadiusTable1 in space mode, otherwise from a 3x5 table kRadiusTable2 of type hashes.
- What a mod could do: Change how far a vehicle's influence or detection reaches, or how big it counts for placement, by editing the scale constants or table entries.
- Luau API suggested: `game.tuning.vehicleRadius(vehicleType)`
- Access: tuning. Value: medium. Difficulty: medium.
- Data: kModeScaleA-D at 0x01474900, 0x01474904, 0x01474908, 0x0147490c; g_13eb95c at 0x013eb95c; kAreaScale at 0x013ec5b4; kRadiusTable1 at 0x01474a28; kRadiusTable2 (15 entries, type hashes such as 0x7d433fad, 0x8f963dcb)
- Trust: verified by name only (function bodies not read). Dev-name column says GetCruisingAltitude for 00c9eb80 but the body is the radius function; trust the body. Constants are addresses only, values not read. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::GetCruisingAltitude | 0x00c9eb80 | 0x00c9ed10 | exact | src/game/SPGonzago/SPVehicle.cpp:3334 |
| cVehicle::GetArea | 0x00c9ec50 | 0x00c9ede0 | exact | src/game/SPGonzago/SPVehicle.cpp:3363 |
| SP::cVehicle::GetVehicleResourceTag | 0x00c9e6d0 | 0x00c9e860 | exact | src/game/SPGonzago/SPVehicle.cpp:3204 |

**Set a vehicle's stance**

- What the game does: SetStance stores a stance value on the vehicle.
- What a mod could do: Make a unit passive, defensive or aggressive from script.
- Luau API suggested: `vehicle.setStance(n)`
- Access: write-field. Value: low. Difficulty: easy.
- Trust: verified in code (functions read). Stance values and their enum names not resolved in this batch. Code reading only; not tried in game.
- Review note: Read SetStance: stores the stance, clears mask 0x300 on the attachment flags and sets 0x100 (stance 0) or 0x200 (stance 1); other stance values not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::SetStance | 0x00c9fa70 | 0x00c9fc00 | exact | src/game/SPGonzago/SPVehicle.cpp:3839 |

**Stop all weapons and tools on a vehicle**

- What the game does: StopAllWeapons walks the vehicle's tool slots and any extra tool slot. For each one that reports active, it removes it from the tool manager. Returns the slot count.
- What a mod could do: Silence a unit's weapons instantly, for example when a scripted cutscene or truce starts.
- Luau API suggested: `vehicle.stopWeapons()`
- Access: call. Value: medium. Difficulty: easy.
- Data: Tool slot array at +0xc64..+0xc68 (16 bytes per slot), extra slot at +0xb60
- Trust: verified by name only (function bodies not read). Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::StopAllWeapons | 0x00c9f250 | 0x00c9f3e0 | exact | src/game/SPGonzago/SPVehicle.cpp:3554 |

**Create the default tool and read weapons from a property list**

- What the game does: CreateDefaultTool builds a vehicle's default tool. ReadWeaponsFromPropList fills the weapon list from a property list. InitLocomotionByPurpose picks a locomotion by purpose.
- What a mod could do: Give a unit a different default weapon, or change its weapon list by editing its property data.
- Luau API suggested: `vehicle.setDefaultTool(toolName)`
- Access: call. Value: medium. Difficulty: medium.
- Data: Property list pointer at +0x160 (mPropertyList); property id 0xf1fae963 transform array; 0x48f5b53 and 0x48f5b54 vector3 properties
- Trust: verified in code (functions read). Property ids are read from source only; their meanings are not confirmed. Code reading only; not tried in game.
- Review note: Read FUN_00ca2e80 only (it is a locomotion-by-purpose setter keyed on mB1c with globals); CreateDefaultTool and ReadWeaponsFromPropList not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::CreateDefaultTool | 0x00ca2ae0 | 0x00ca2c70 | exact | src/game/SPGonzago/SPVehicle.cpp:4875 |
| SP::cVehicle::ReadWeaponsFromPropList | 0x00caa980 | 0x00caab20 | equivalent | - |
| SP::cVehicle::InitLocomotionByPurpose | 0x00ca2e80 | 0x00ca3010 | equivalent | src/game/SPGonzago/SPVehicle.cpp:4881 |

**Speed-based movement effects, sounds and the stunned-cling effect on vehicles**

- What the game does: The vehicle view picks a movement effect from its speed stat and its type: ground vehicles use civ_vehicle_ground_moving_slow/medium/fast, boats civ_vehicle_boat_wake_slow/medium/fast and air vehicles civ_vehicle_air_contrails_slow/medium/fast. Thresholds are 0.33 and 0.66. It also posts a sound message (0x347536b) for the vehicle's audio.
- What a mod could do: Swap movement effects or sound cues for vehicle types, or add a new speed tier.
- Luau API suggested: `ribosome.presentation.setVehicleEffect(kind, speedTier, name)`
- Access: tuning. Value: medium. Difficulty: easy.
- Data: Effect names civ_vehicle_ground_moving_*, civ_vehicle_boat_wake_*, civ_vehicle_air_contrails_*; audio message id 0x347536b; PostSoundMessage at 0x00572020
- Trust: verified in code (functions read). Effect names are only read from source, not checked against the game's effect files. Code reading only; not tried in game.
- Review note: Merged with the stunned-cling and debug vehicle effect finding (same function 00e956f0, HandleSimulationUpdate). Read the first part: the model flag handling and the debug effect 0x2b255e5; the speed tiers and effect names were not re-read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicleView::HandleSimulationUpdate | 0x00e956f0 | 0x00e956d0 | equivalent | src/game/SPGonzago/SPVehicleView.cpp:1364 |
| SP::cVehicleView::MakeView | 0x00e94d10 | 0x00e94cf0 | equivalent | src/game/SPGonzago/SPVehicleView.cpp:1132 |

### Vehicle orders and AI

Order queues, targeting, movement, formations and the global AI ticker.

**Vehicle order queue: read, set, move, modify**

- What the game does: Vehicles keep a vector of tVehicleOrders. The code can set the full list (SetOrders), move an order (MoveOrder), replace the target of an order (ModifyOrderTarget), force an update (ForceOrdersUpdate), read the front order (GetFrontOrder), and insert or erase entries from the vector (the vector erase and insert helpers are exact).
- What a mod could do: Read what a unit is doing, queue a move, or change a unit's target from a script.
- Luau API suggested: `vehicle.orders() ; vehicle.setOrders(list); vehicle.modifyTarget(i, target)`
- Access: call. Value: medium. Difficulty: medium.
- Data: tVehicleOrders element type; eastl::vector sp_vector_allocator
- Trust: verified in code (functions read). SetOrders and MoveOrder are reconstructed from a slice file, not the main SPVehicle.cpp. Writing orders directly can bypass the AI's bookkeeping. Code reading only; not tried in game.
- Review note: Corrected from the slice: SetOrders (00cac000) takes (object, kind, extra), clears the current orders via FUN_00caa900, appends one order with the political id and calls ForceOrdersUpdate; it does not set a whole list. MoveOrder (00cac0e0) takes (Vec3 position by value, extra), clears orders and appends an order of kind 6 at the position. Both are named in the file only by FUN_ addresses in the slice; the dev names are the data's. Useful for 'send this vehicle there'.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::SetOrders | 0x00cac000 | 0x00cac1a0 | exact | match/slices/s00cab550/s00cab550.cpp |
| SP::cVehicle::MoveOrder | 0x00cac0e0 | 0x00cac280 | exact | match/slices/s00cab550/s00cab550.cpp |
| SP::cVehicle::ModifyOrderTarget | 0x00c9fa30 | 0x00c9fbc0 | exact | src/game/SPGonzago/SPVehicle.cpp:3824 |
| SP::cVehicle::ForceOrdersUpdate | 0x00c9f7c0 | 0x00c9f950 | equivalent | src/game/SPGonzago/SPVehicle.cpp:3785 |
| SP::cVehicle::GetFrontOrder | 0x00ca71d0 | 0x00ca7360 | equivalent | src/game/SPGonzago/SPVehicle.cpp:5547 |
| SP::tVehicleOrders::operator= | 0x00ca0940 | 0x00ca0ad0 | exact | src/game/SPGonzago/SPVehicle.cpp:4273 |

**Behavior-tree end reasons as numbered strings**

- What the game does: Each behavior-tree order ends with a short numbered message through SetBTEndInfo, such as '(44) DC: defended city destroyed', '(40a) BC: normal completion', '(39a) BC: not enough money', '(31) TR: path failure' and '(34) TR: already exists'. These are the reasons the AI gives for finishing or failing an order.
- What a mod could do: Log why AI orders end, or react to a specific failure such as an order that failed for lack of money.
- Luau API suggested: `ribosome.on('vehicle.orderEnded', fn(vehicle, reason))`
- Access: hook. Value: high. Difficulty: easy.
- Data: String prefixes: (1) No target, (2) Invalid target, (3) No attack order, (19)/(20) trade no city, (31)-(36) TR, (37)-(41) BC, (42)-(43) MTP, (44) DC, (6.5) convert complete, (7)-(10) convert errors
- Trust: verified in code (functions read). The string is passed as a char pointer; hooking the function gets it directly. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::SetBTEndInfo | 0x00ca7250 | 0x00ca73e0 | exact | src/game/SPGonzago/SPVehicle.cpp:5575 |

**Attack target validation and attack-unit order**

- What the game does: IsValidFireTarget rejects a null target, a target of the same owner, a target with a certain sub-type count, and a target whose state marks it as untargetable. AttackUnitOrder_Tick takes the current target, checks it, marks it with flag 0x800 when the vehicle is in a particular state, and otherwise ends the order with '(1) No target.' or '(2) Invalid target.'
- What a mod could do: Change which units are valid targets, for example to let a unit attack a neutral or hidden target, or to protect a unit type from being targeted.
- Luau API suggested: `ribosome.hook('vehicle.isValidTarget', fn(attacker, target) -> bool)`
- Access: hook. Value: medium. Difficulty: hard.
- Data: Target lookup property id 0x13f94d4 and 0x17f243b, 0x403df5f; flag 0x800 on target at +0x50; threshold DAT_013ec4d0
- Trust: verified in code (functions read). Several property ids are unnamed and the threshold value is not read. Code reading only; not tried in game.
- Review note: Read IsValidFireTarget and FUN_00dc4f90. Corrected: it rejects null, targets flagged by property 0x17f243b, targets with GetFileCount()==2, a same-id target unless the shooter id is -1, and a target whose 0x403df5f object has id -1 or field 0x224 above a global threshold. FUN_00dc4f90 (the strings (1) No target. and (2) Invalid target.) is not named AttackUnitOrder_Tick in the file; the 0x800 flag is set on the target's sub-object at +0x50 when a vtable check on the vehicle passes.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::IsValidFireTarget | 0x00dc4e20 | 0x00dc4db0 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:2645 |
| SP::VehicleTree::AttackUnitOrder_Tick | 0x00dc4f90 | 0x00dc4f20 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:2702 |

**Fire-at-target and air-attack ticks**

- What the game does: FireAtTarget_Tick fires at the current target. AirAttack_Tick runs an air attack. AttackUnit and FireAtTarget run through the same behavior-tree states.
- What a mod could do: Change fire cadence for a unit type, or script an air strike.
- Luau API suggested: `ribosome.hook('vehicle.fire', fn(vehicle, target))`
- Access: hook. Value: medium. Difficulty: medium.
- Trust: verified by name only (function bodies not read). Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::VehicleTree::FireAtTarget_Tick | 0x00dcb6e0 | 0x00dcb670 | exact | match/slices/s00dcab20/s00dcab20.cpp |
| SP::VehicleTree::AirAttack_Tick | 0x00dc9770 | 0x00dc9700 | equivalent | - |

**Defend-city order tick**

- What the game does: DefendCityOrder_Tick runs every 3 seconds. It checks the defended city is still alive and owned by the same political id as the vehicle. If the city is gone, it ends the order with '(44) DC: defended city destroyed' and clears the order.
- What a mod could do: Change how long units keep guarding a city, or trigger a reaction when a defended city falls.
- Luau API suggested: `ribosome.on('city.defendedLost', fn(vehicle, city))`
- Access: hook. Value: medium. Difficulty: medium.
- Data: Interval 3.0 seconds (literal in code); ownership via political id
- Trust: verified in code (functions read). Interval taken from the literal in the code. Code reading only; not tried in game.
- Review note: Read DefendCityOrder_Tick: 3-second timer, ends with '(44) DC: defended city destroyed' if the city (cast 0xee9b2232) is gone or changed owner, else picks the nearest valid hostile.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::VehicleTree::DefendCityOrder_Tick | 0x00dc6a70 | 0x00dc6a00 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3022 |

**Group orders, invitations and moving formations**

- What the game does: cVehicleGroupOrder::Init and InviteVehicle add a vehicle to a group and invite it. ActivateInvitation accepts the invite. cMovingFormation holds per-vehicle slots, and FormationMoveToTargets moves the group. ValidateFormationSlots checks the slots. GetGroupOrder finds a vehicle's group.
- What a mod could do: Create groups of units, send invitations, or move a formation from script.
- Luau API suggested: `game.groups.create(vehicles); game.groups.invite(vehicle, group)`
- Access: call. Value: medium. Difficulty: hard.
- Data: Group storage mGroupOrders in the ticker
- Trust: verified by name only (function bodies not read). Formation shapes are not traced. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicleGroupOrder::Init | 0x00dc7dd0 | 0x00dc7d60 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3549 |
| SP::cVehicleGroupOrder::InviteVehicle | 0x00dc8c00 | 0x00dc8b90 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3610 |
| SP::cVehicleGroupOrder::ActivateInvitation | 0x00dcc350 | 0x00dcc2e0 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4049 |
| SP::cVehicleGroupOrder::FormationMoveToTargets | 0x00dcf2e0 | 0x00dcf270 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4776 |
| SP::ValidateFormationSlots | 0x00dc7590 | 0x00dc7520 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3380 |
| SP::cVehicleTicker::GetGroupOrder | 0x00dcd430 | 0x00dcd3c0 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4393 |
| SP::cMovingFormation::cMovingFormation | 0x00dcd590 | 0x00dcd520 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4420 |

**Harvest, flee to city, and search-and-destroy orders**

- What the game does: HarvestResourceOrder_Activate and _Tick make a vehicle gather a resource, FindNearestReachableCommodity finds the nearest one, FleeToClosestCity_Activate and _Tick send a vehicle to the nearest city to flee, and SearchAndDestroy_Tick hunts a target.
- What a mod could do: Change resource gathering, flee behaviour, or search-and-destroy targets.
- Luau API suggested: `ribosome.hook('vehicle.findResource', fn(vehicle, candidates) -> resource)`
- Access: hook. Value: medium. Difficulty: medium.
- Trust: verified by name only (function bodies not read). Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::VehicleTree::HarvestResourceOrder_Activate | 0x00dcd050 | 0x00dccfe0 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4282 |
| SP::VehicleTree::HarvestResourceOrder_Tick | 0x00dcab20 | 0x00dcaab0 | equivalent | - |
| SP::FindNearestReachableCommodity | 0x00dcd720 | 0x00dcd6b0 | exact | match/slices/s00dcd720/s00dcd720_lift.cpp |
| SP::VehicleTree::FleeToClosestCity_Activate | 0x00dcd180 | 0x00dcd110 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4358 |
| SP::VehicleTree::FleeToClosestCity_Tick | 0x00dcb660 | 0x00dcb5f0 | exact | match/slices/s00dcab20/s00dcab20.cpp |
| SP::VehicleTree::SearchAndDestroy_Tick | 0x00dcb8e0 | 0x00dcb870 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3896 |

**Standard vehicle move tick and move-to-point orders**

- What the game does: StandardVehicleMoveTick is the shared per-step move logic used by many orders. MoveToPointOrder_Activate and _Tick send a vehicle to a point and end with '(43) MTP: normal completion' or '(42) MTP: bad orders'.
- What a mod could do: Give units a scripted move order to a point, or change how all move orders step.
- Luau API suggested: `vehicle.moveTo(point)`
- Access: call. Value: medium. Difficulty: easy.
- Trust: verified by name only (function bodies not read). Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::StandardVehicleMoveTick | 0x00dc95b0 | 0x00dc9540 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3656 |
| SP::VehicleTree::MoveToPointOrder_Activate | 0x00dccfd0 | 0x00dccf60 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4264 |
| SP::VehicleTree::MoveToPointOrder_Tick | 0x00dcaad0 | 0x00dcaa60 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3878 |

**Fire on targets of opportunity while moving**

- What the game does: OpportunityFire_Tick looks for a target in range while the vehicle moves. IsOpportunityTarget filters candidates and GetBestOpportunityTarget picks the best one. Out-of-range states use OutOfRange_Decide and LeashedOutOfRange_Decide to decide whether to break off.
- What a mod could do: Make units shoot at passing targets more or less often, or pick different targets.
- Luau API suggested: `ribosome.hook('vehicle.pickOpportunityTarget', fn(vehicle, candidates) -> target)`
- Access: hook. Value: medium. Difficulty: hard.
- Trust: verified by name only (function bodies not read). Range values are not traced. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::VehicleTree::OpportunityFire_Tick | 0x00dc5670 | 0x00dc5600 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:2857 |
| `anonymous namespace'::IsOpportunityTarget | 0x00dc67d0 | 0x00dc6760 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:2919 |
| `anonymous namespace'::GetBestOpportunityTarget | 0x00dc69a0 | 0x00dc6930 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:2991 |
| SP::VehicleTree::OutOfRange_Decide | 0x00dc54e0 | 0x00dc5470 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:2819 |
| SP::VehicleTree::LeashedOutOfRange_Decide | 0x00dc6d60 | 0x00dc6cf0 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3105 |

**Parking, repark and maintain-position**

- What the game does: FindParkingSpace and AttemptRepark find a free spot and move a vehicle back to it. MaintainPosition holds a vehicle near its spot.
- What a mod could do: Change where idle units park, or keep units stationed.
- Luau API suggested: `vehicle.parkAt(point)`
- Access: call. Value: low. Difficulty: medium.
- Trust: verified by name only (function bodies not read). Two functions are not byte-exact. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::FindParkingSpace | 0x00dc8f30 | 0x00dc8ec0 | complete-not-exact | - |
| `anonymous namespace'::AttemptRepark | 0x00dc9430 | 0x00dc93c0 | complete-not-exact | - |
| `anonymous namespace'::MaintainPosition | 0x00dc95e0 | 0x00dc9570 | exact | match/slices/s00dc95e0/s00dc95e0.cpp |

**Global vehicle AI ticker**

- What the game does: cVehicleTicker is a singleton that owns all group orders and vox sound ids. Its constructor registers it with the ticker system. OnTick is the per-update entry point that drives all vehicle AI. ClearOrders empties the order list. MaintainPosition and the idle, confused and do-nothing ticks are the per-state updates it runs.
- What a mod could do: Run custom logic once per update for all vehicles, which is the cleanest place to add a mod AI pass.
- Luau API suggested: `ribosome.on('update.vehicleAI', fn(dt))`
- Access: hook. Value: medium. Difficulty: medium.
- Data: Vectors mGroupOrders and mVoxSoundIds in the ticker
- Trust: verified by name only (function bodies not read). OnTick is complete but not byte-exact. Its exact hook point and threading (main sim thread assumed) are not confirmed. Code reading only; not tried in game.
- Review note: Only the constructor (00dc7d70), ClearOrders (00dc7540) and Idle_Activate (00dc77d0) were read; OnTick (00dcedb0) has no source here and is judged from the name. The finding's description of 00dc77d0 and 00dc7390 as per-state ticks that OnTick runs is unconfirmed; Idle_Activate just finds the nearest star record. Whether OnTick runs each frame for all vehicles is name-only.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicleTicker::OnTick | 0x00dcedb0 | 0x00dced40 | complete-not-exact | - |
| SP::cVehicleTicker::cVehicleTicker | 0x00dc7d70 | 0x00dc7d00 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3528 |
| SP::cGonzagoSimulatorSingletonT<SP::cVehicleTicker>::Instance | 0x00c9efc0 | 0x00c9f150 | exact | match/synth/singleton_lazy_new_eastl.cpp |
| SP::cVehicleTicker::ClearOrders | 0x00dc7540 | 0x00dc74d0 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3368 |
| SP::VehicleTree::Idle_Activate | 0x00dc77d0 | 0x00dc7760 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3448 |
| SP::VehicleTree::Confused_Tick | 0x00dc7390 | 0x00dc7320 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:3308 |

**Path-and-turn locomotion and collision avoidance**

- What the game does: cPathAndTurnLocomotion calculates path segments (CalculateSegment2), runs the path (Execute), looks for the next turn (FindNextTurn) and stops for other vehicles (StopForOtherVehicles). OnPathCompleted fires when the path finishes. The two last functions are only partly reconstructed.
- What a mod could do: Tune how units turn and wait for each other, or react when a unit finishes a path.
- Luau API suggested: `ribosome.on('vehicle.pathDone', fn(vehicle))`
- Access: hook. Value: medium. Difficulty: hard.
- Trust: verified by name only (function bodies not read). FindNextTurn and StopForOtherVehicles are partial and less trustworthy. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| `anonymous namespace'::cPathAndTurnLocomotion::Execute | 0x00ca8b10 | 0x00ca8cb0 | equivalent | src/game/SPGonzago/SPVehicle.cpp:6142 |
| `anonymous namespace'::cPathAndTurnLocomotion::CalculateSegment2 | 0x00ca1310 | 0x00ca14a0 | equivalent | src/game/SPGonzago/SPVehicle.cpp:4585 |
| `anonymous namespace'::cPathAndTurnLocomotion::FindNextTurn | 0x00ca2370 | 0x00ca2500 | partial | src/game/SPGonzago/SPVehicle.cpp:4861 |
| `anonymous namespace'::cPathAndTurnLocomotion::StopForOtherVehicles | 0x00ca28a0 | 0x00ca2a30 | partial | src/game/SPGonzago/SPVehicle.cpp:4868 |
| SP::cVehicle::OnPathCompleted | 0x00ca9820 | 0x00ca99c0 | equivalent | src/game/SPGonzago/SPVehicle.cpp:6377 |

**Nearest city and reachability queries**

- What the game does: GetNearestCity returns the nearest city to a vehicle. CanReachCity and CanReachMineral test whether the vehicle can get to a city or a mineral deposit.
- What a mod could do: Pick the nearest city for a mod order, or check whether a unit can reach a resource before sending it.
- Luau API suggested: `vehicle.nearestCity(); vehicle.canReachCity(city)`
- Access: call. Value: low. Difficulty: easy.
- Trust: verified by name only (function bodies not read). Code reading only; not tried in game.
- Review note: 00c9f3d0 is a cached-reference getter that clears the cached ref when it becomes invalid; it does not compute a nearest city. Not read in detail for the others.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::GetNearestCity | 0x00c9f3d0 | 0x00c9f560 | exact | src/game/SPGonzago/SPVehicle.cpp:3617 |
| SP::cVehicle::CanReachMineral | 0x00c9fe40 | 0x00c9ffd0 | exact | src/game/SPGonzago/SPVehicle.cpp:3982 |
| SP::cVehicle::CanReachCity | 0x00ca8340 | 0x00ca84d0 | exact | src/game/SPGonzago/SPVehicle.cpp:6061 |

**Whether a vehicle may occupy a spot on the planet**

- What the game does: TerrainFlagForType tests bit patterns in the planet model's average-radius value for three terrain classes. CanOccupyTerrain applies that test, then, for non-zero classes other than 2, requires the spot to be on the same continent as the vehicle's current position.
- What a mod could do: Let units cross water or land they normally cannot, or keep specific units ashore, by changing the terrain check.
- Luau API suggested: `ribosome.hook('vehicle.canOccupyTerrain', fn(vehicle, data) -> bool)`
- Access: hook. Value: medium. Difficulty: medium.
- Data: mFieldB1c (terrain class: 0, 1, 2), planet model GetAverageRadius and GetContinent
- Trust: verified by name only (function bodies not read). The terrain-class meanings (land, water, air) are inferred from the code shape. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::CanOccupyTerrain | 0x00c9e960 | 0x00c9eaf0 | exact | src/game/SPGonzago/SPVehicle.cpp:3275 |
| TerrainFlagForType | 0x00c9e8e0 | 0x00c9ea70 | exact | src/game/SPGonzago/SPVehicle.cpp:3260 |

**Military attack-city order and best city target**

- What the game does: cMilitaryAttackCityOrder::Init sets up an attack on a city. GetCurrentTarget returns the current target. AttackCityOrder_Activate starts the attack. GetBestCityTarget picks a city for a tribe: it keeps the combatant if it already belongs to the tribe, or otherwise picks a random tribe member.
- What a mod could do: Choose which city a unit group attacks, or override the target picker.
- Luau API suggested: `ribosome.hook('military.pickCityTarget', fn(tribe, combatant) -> combatant)`
- Access: hook. Value: medium. Difficulty: medium.
- Data: Attachment ids 0x0436f315 and 0x0e9cb8ba used to test tribe ownership; RNG gRandomLCG
- Trust: verified in code (functions read). The random choice means a hook must be deterministic if it wants repeatable results. Code reading only; not tried in game.
- Review note: Read GetBestCityTarget: returns the combatant if its attachment 0x436f315 or 0x0e9cb8ba belongs to the tribe, else repeatedly picks a random living (state 0) tribe member via gRandomLCG. Read GetCurrentTarget: it validates the cached target (building or vehicle) and otherwise looks for another; it does not simply return a stored target. Init and Activate not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cMilitaryAttackCityOrder::Init | 0x00dce970 | 0x00dce900 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4607 |
| SP::cMilitaryAttackCityOrder::GetCurrentTarget | 0x00dcfc90 | 0x00dcfc20 | equivalent | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:4941 |
| SP::VehicleTree::AttackCityOrder_Activate | 0x00dd0230 | 0x00dd01c0 | exact | src/game/SPGonzago/SPVehicleBehaviorTree.cpp:5095 |
| SP::GetBestCityTarget | 0x00cc15b0 | 0x00cc1730 | equivalent | src/game/SPGonzago/SPWeapons.cpp:7197 |

### Space-stage view of civilizations, cities and buildings

How the space stage (and the planet map) sees cities, buildings, owners and civilizations. These functions are also reachable from the civilization stage.

**Object-link getters for tribes, cities, stars, civilizations**

- What the game does: A group of small getters link objects together: GetPlayer and GetCivilizations on the noun manager; Tribe::GetMembers and GetSpecies; Star::GetSolarSystem; City::GetCityHall, GetCivilization and GetVehicleSpecialty; Turret::GetCity; Civilization::GetModelTypeKey; CommunityEditor::IsActive; SPUISpace::GetMinimap.
- What a mod could do: Walk from a city to its civilization and hall, from a tribe to its members or species, or list all civilizations.
- Luau API suggested: `game.city(id).civilization, game.tribe(id).members`
- Access: read-field, call. Value: medium. Difficulty: easy.
- Trust: verified in code (functions read). Each getter is a field read; all offsets are as in the file.
- Review note: Read SPLinkMissingB.cpp. These are one-field readers at hardcoded offsets in reconstructed stub structs (City+0x320 hall, City+0x590 civilization, Tribe+0x340 members), so every offset is unverified against the game's real layouts. GetPlayer (00b1f9c0) is a stub returning &field at +0x5c named GetItemID in the file, so the 'player' name is doubtful. GetSolarSystem lazily fills its value (calls sub_b700 when 0), so it is not a plain getter. GetCivilizations is the game-data list for type 0x018c816a plus 4.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameNounManager::GetPlayer | 0x00b1f9c0 | 0x00b1f900 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:76 |
| SP::cGameNounManager::GetCivilizations | 0x00b25ca0 | 0x00b25c80 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:38 |
| SP::cTribe::GetMembers | 0x00c8e810 | 0x00c8e9a0 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:231 |
| SP::cTribe::GetSpecies | 0x00c8e820 | 0x00c8e9b0 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:238 |
| SP::cStar::GetSolarSystem | 0x00c8b770 | 0x00c8b900 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:227 |
| SP::cCity::GetCityHall | 0x00bd9b40 | 0x00bd9c90 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:124 |
| SP::cCity::GetCivilization | 0x00bd9bf0 | 0x00bd9d40 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:130 |
| SP::cCity::GetVehicleSpecialty | 0x00bd81d0 | 0x00bd8320 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:118 |
| SP::cTurret::GetCity | 0x00bce5c0 | 0x00bce730 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:112 |
| SP::cCivilization::GetModelTypeKey | 0x00bf9770 | 0x00bf98b0 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:140 |
| SP::cCommunityEditor::IsActive | 0x00d09660 | 0x00d096a0 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:248 |
| SP::cSPUISpace::GetMinimap | 0x01067e60 | 0x01067e70 | exact | src/game/SPGonzago/SPLinkMissingB.cpp:267 |

**Player city, civilization and political id lookups**

- What the game does: GetPlayerPoliticalID returns the player empire id only for five game modes (ids 0x1654c01, 0x1654c02, 0x1654c04, 0x1654c05, 0x1654c10) and -1 otherwise. GetPlayerCity returns the player's city, GetPlayerCivilization the player's civilization, GetCivilizationById looks one up by id.
- What a mod could do: Find the player's city or civilization, or the political id for the current mode.
- Luau API suggested: `game.player().city, game.civilization(id)`
- Access: call. Value: medium. Difficulty: easy.
- Data: Game mode ids 0x1654c01, 0x1654c02, 0x1654c04, 0x1654c05, 0x1654c10
- Trust: verified in code (functions read).
- Review note: Read all four. GetPlayerPoliticalID is exact. GetPlayerCity (00b25c30) returns the first entry of a game-data list (type 0x018c43e8) whose location is active; 'the player's city' is an inference. GetPlayerCivilization = GetCivilizationById(player empire's political id). Ribosome already has game.player(), so the value is mostly the civ-stage lookups.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cGameNounManager::GetPlayerPoliticalID | 0x00b1f9d0 | 0x00b1f910 | exact | src/game/SPGonzago/SPGameNounManager.cpp:2153 |
| SP::cGameNounManager::GetPlayerCity | 0x00b25c30 | 0x00b25c10 | exact | src/game/SPGonzago/SPGameNounManager.cpp:3887 |
| SP::cGameNounManager::GetPlayerCivilization | 0x00b25fb0 | 0x00b25f90 | exact | src/game/SPGonzago/SPGameNounManager.cpp:3965 |
| SP::cGameNounManager::GetCivilizationById | 0x00b25f40 | 0x00b25f20 | exact | src/game/SPGonzago/SPGameNounManager.cpp:3949 |

**Track city capture, destruction and sue-for-peace on a planet**

- What the game does: CheckForCityDestruction, UpdateCityCaptureStates and CheckForSueForPeace run each planet tick. They decide when a city is captured or razed, and when the enemy can sue for peace. CheckForSueForPeace ends in a peace path shared with the relationship code.
- What a mod could do: Fire a mod event when a city is captured or destroyed; alter the peace conditions; grant rewards on razing.
- Luau API suggested: `ribosome.on('city.captured', fn); ribosome.on('city.destroyed', fn); ribosome.on('peace.offered', fn)`
- Access: hook, event, call. Value: medium. Difficulty: medium.
- Data: Planet high-LOD object; city state fields not named here.
- Trust: verified in code (functions read). Source only. The conditions were read at a high level, not step by step. Events would need a hook at the state change, not the tick, to avoid duplicates.
- Review note: Read OnTick, FUN_00ffaf20 and the head of CheckForCityDestruction and FUN_00ffabc0. These belong to the space-stage planet simulator (record type 5 / UFO), not the civ stage. FUN_00ffaf20 decays each city's capture meter (field 0x748) and clears the capturer id when it hits 0; CheckForCityDestruction compares city positions to water height. The sue-for-peace body was not traced. Name mapping (UpdateCityCaptureStates, CheckForSueForPeace) is unconfirmed.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimPlanetHighLOD::CheckForCityDestruction | 0x00ffb830 | 0x00ffb6e0 | equivalent | src/game/SPGonzago/SPSimulatorPlanet.cpp:4005 |
| SP::cSPSimPlanetHighLOD::UpdateCityCaptureStates | 0x00ffaf20 | 0x00ffadd0 | equivalent | src/game/SPGonzago/SPSimulatorPlanet.cpp:3695 |
| SP::cSPSimPlanetHighLOD::CheckForSueForPeace | 0x00ffabc0 | 0x00ffaa70 | equivalent | src/game/SPGonzago/SPSimulatorPlanet.cpp:3619 |
| SP::cSPSimPlanetHighLOD::OnTick | 0x00ffbb20 | 0x00ffb9d0 | equivalent | src/game/SPGonzago/SPSimulatorPlanet.cpp:4106 |

**Read colony, city and building counts for a planet**

- What the game does: HasColony checks whether a civ is a home planet of the player, including a building count above one. GetBuildingCount totals buildings over all civ cities; GetTurretAndBuildingCounts returns both totals; GetCities returns the city list.
- What a mod could do: Read how built up a planet is, decide when a colony counts as established, or gate a mission on building counts.
- Luau API suggested: `game.planet(id).buildingCount() ; game.planet(id).turretAndBuildingCounts()`
- Access: call, read-field. Value: medium. Difficulty: easy.
- Data: Counts come from civ -> cities -> GetNumBuildings. HasColony body is a home-planet-of-player test (the dev name is a guess).
- Trust: verified in code (functions read). HasColony's dev name does not match the body (the body tests player-owned home planets). Treat the name as unverified.
- Review note: Read HasColony (00c70150): its body is IsHomePlanetOfPlayer (record type 5, any city of the player's civ, optionally with more than one building), not a colony count; the name is wrong. Other functions not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::HasColony | 0x00c70150 | 0x00c702f0 | equivalent | src/game/SPGonzago/SPPlanet.cpp:9779 |
| SP::GetBuildingCount | 0x00c702f0 | 0x00c70490 | exact | src/game/SPGonzago/SPPlanet.cpp:9820 |
| SP::GetTurretAndBuildingCounts | 0x00c70380 | 0x00c70520 | equivalent | src/game/SPGonzago/SPPlanet.cpp:9835 |
| SP::cPlanet::GetCities | 0x00c73520 | 0x00c736c0 | equivalent | src/game/SPGonzago/SPPlanet.cpp:9293 |

**Set a planet destination and fly the UFO to it**

- What the game does: SetPlanetDestination and SetPlanetDestinationFromOffset set where the UFO flies from a click or an offset. FlyToPlanet starts the flight to a planet. OnPlanetMoveDone and OnStarMoveDone run when a move finishes.
- What a mod could do: Send the UFO to a chosen planet from a script (a tour, a quest step); react when the UFO arrives.
- Luau API suggested: `game.ufo.flyTo(planet); ribosome.on('ufo.arrived', fn)`
- Access: call, event, hook. Value: medium. Difficulty: easy.
- Data: Destination as float x,y,z plus flags a, b, c, d (bytes).
- Trust: verified in code (functions read). Source only; not run in game. Whether a flight can be started while another is in progress was not traced.
- Review note: Read SetPlanetDestination (needs non-zero dest vector and mpGame->testA(), writes four bytes) and FlyToPlanet (requires the interplanetary drive in the inventory, sets destination, plays the reticle effect). A script call must satisfy the drive check or call SetDestination directly. OnPlanetMoveDone/OnStarMoveDone not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPSimulatorPlayerUFO::SetPlanetDestination | 0x00ffc350 | 0x00ffc200 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:1533 |
| SP::cSPSimulatorPlayerUFO::SetPlanetDestinationFromOffset | 0x00ffe570 | 0x00ffe410 | equivalent | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2492 |
| SP::cSPSimulatorPlayerUFO::FlyToPlanet | 0x00ffdc20 | 0x00ffdac0 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2211 |
| SP::cSPSimulatorPlayerUFO::OnPlanetMoveDone | 0x01000520 | 0x010003c0 | exact | src/game/SPGonzago/SPSimulatorPlayerUFO.cpp:2714 |
| SP::cSPSimulatorPlayerUFO::OnStarMoveDone | 0x00fff6a0 | 0x00fff540 | exact | match/slices/s00ffe860/s00ffe860_g7.cpp |

**Civilization specialty scoring and city queries**

- What the game does: Civilization helpers count cities by continent and by specialty, search for cities that match a specialty flag, and score a civ for a specialty by adding a bonus for its own specialty plus a weighted count of star neighbours. FUN_00bf1e20 counts sibling civs that share a specialty.
- What a mod could do: Read how strong a civ is in a specialty, or alter the scoring to change which civ takes a planet or city.
- Luau API suggested: `game.civ(id).specialtyScore(s); game.civ(id).citiesIn(continent)`
- Access: read-field, call. Value: medium. Difficulty: medium.
- Data: specialty id 4 always scores 1; bonus 3; scale g_civStarCountScale; cities at field +0x9c/+0xa0
- Trust: verified in code (functions read). Helper names are placeholders. The specialty meanings and the weight g_civStarCountScale value are not verified.
- Review note: Read FUN_00bf1fd0: score = 1 for specialty 4; else 3 if own specialty matches, plus star-neighbour counts times g_civStarCountScale, plus per-city terms. Placeholder names; others not read.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cCivilization::FUN_00bf1fd0 (specialty score) | 0x00bf1fd0 | 0x00bf2110 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:2236 |
| cCivilization::FUN_00bf1e20 (sibling count) | 0x00bf1e20 | 0x00bf1f60 | partial | src/game/SPGonzago/_at_00bf0000.cpp:2182 |
| cCivilization::FUN_00bf2170 | 0x00bf2170 | 0x00bf22b0 | exact | src/game/SPGonzago/_at_00bf0000.cpp:2276 |
| CStub::FUN_00bf00a0 (continent and specialty query) | 0x00bf00a0 | 0x00bf01e0 | exact | src/game/SPGonzago/_at_00bf0000.cpp:1767 |
| CStub::FUN_00bf01f0 (count cities by specialty) | 0x00bf01f0 | 0x00bf0330 | exact | src/game/SPGonzago/_at_00bf0000.cpp:1806 |
| CStub::FUN_00bf0260 (count cities by flag) | 0x00bf0260 | 0x00bf03a0 | exact | src/game/SPGonzago/_at_00bf0000.cpp:1821 |

**Civilization turn logic: vehicle buying and relations**

- What the game does: Each civilization's update runs sub-ticks. The active mode's sub-tick 1 runs only in one tool mode (value 5) and picks a random city, counts vehicles across cities, and caps them at 15 with up to three per city. The update also buys vehicles for the player's first city 1 in 10 ticks while money is under 1000. For other civilizations it checks each rival's relation and makes decisions when the relation is 1 or lower.
- What a mod could do: Tune how many vehicles AI civs field, change the buy threshold of 1000 money or the 1-in-10 odds, or react when a civ buys a vehicle.
- Luau API suggested: `ribosome.on('civ.update', fn(civ)); game.civ.setVehicleCap(n)`
- Access: tuning, write-field, call, hook. Value: medium. Difficulty: medium.
- Data: constants: tool mode 5, cap 15, per-city 3, money 1000.0f, relation threshold 1; GetRelation(self, other, 1); GetVehicleSpecialty; SetupVehicle
- Trust: verified by name only (function bodies not read). Thresholds are literal values in the code, so they could be retail data or decompile artefacts. Not validated in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| Civ::Update (civilization tick) | 0x00bfbbf0 | 0x00bfbd30 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:5133 |
| Civ::SubTick1 (vehicle cap and spawn) | 0x00bfb930 | 0x00bfba70 | equivalent | src/game/SPGonzago/_at_00bf0000.cpp:5029 |

**Star manager: names, visibility and feedback for star and planet objects**

- What the game does: cStarManager keeps records for star systems and planets on the map. LoadFromObject copies the object name (WString at +0x10) into the agent record and reads a species profile at +0x48. UpdateVisibility computes orbit radii for a star system (inner and outer) and shows or hides a planet based on distance from a point; a flag at mnFlags bit 2 or state 2 gates the update. Reset, Shutdown, UpdateItem and EraseFeedback manage the records and remove feedback entries.
- What a mod could do: Read or change star and planet names as shown on the space map. Force planets to show or hide. Read the species profile linked to a star record.
- Luau API suggested: `game.stars.setName(id, text) / game.planets.setVisible(id, bool) / game.stars.speciesProfile(id)`
- Access: read-field, write-field, call. Value: low. Difficulty: medium.
- Data: Object fields: +0x7c handle (0 = pending, 0xffffffff = none), +0x10 name, +0x48 species profile. Handle table decoding (nHandle >> 12, & 0xfff, stride 0x14). Visibility uses orbit radius queries on the solar system (cStar_GetOrbitRadius with args 1 and 2).
- Trust: verified by name only (function bodies not read). Read from the decompiled C++ only; not tested in the game. Field offsets come from the decompile and need checking against the struct definitions. The handle table layout is inferred from the arithmetic.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cStarManager::LoadFromObject | 0x00bad940 | 0x00badad0 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:1905 |
| cStarManager::UpdateVisibility | 0x00badae0 | 0x00badc70 | complete-not-exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:1979 |
| cStarManager::Reset | 0x00bad810 | 0x00bad9a0 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:1855 |
| cStarManager::Shutdown | 0x00bad8d0 | 0x00bada60 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:1883 |
| cStarManager::UpdateItem | 0x00badd10 | 0x00badea0 | equivalent | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2030 |
| cStarManager::EraseFeedback | 0x00bad7a0 | 0x00bad930 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:1840 |
| eastl::map<SP::cCivilization *,unsigned int,eastl::less<SP::cCivilization *>,eastl::allocator>::operator[] | 0x00badea0 | 0x00bae030 | exact | src/game/SPGonzago/SPUIGlobalUICiv.cpp:2095 |

**Building damage entry point, space city capture and attack timers**

- What the game does: Building TakeDamage (00bcf6f0): returns if destroyed; type 0x0b restarts a city timer; type 0x0c from another empire goes to the city's own handler; type 0x10 spawns effect 0xa14e0379 and adds to the civilization counter; other types in game mode 0x1654c05 (space) may be turned into city capture: damage * city-capture factor * a value interpolated between two space-combat tuning values by (building count / 12), passed to the capture routine F00be9b20. Ordinary cases call TakeDamageBase. In game mode 0x1654c04 an enemy hit records a fought-enemy relationship event 0x526e501 and, if the attacker is the player, shows an attack effect on a 5-second timer. The space tuning singleton and combat tuning getters are separate objects with no addresses given here.
- What a mod could do: React to a building being hit, add custom damage types, or adjust the attack timer.
- Luau API suggested: `ribosome.on('building.hit', fn(building, damage, attacker)) via a hook on 00bcf6f0; capture factor via a hook on the tuning getter (address not given)`
- Access: read-field, write-field, hook. Value: high. Difficulty: medium.
- Data: Attribute table for buildings, with field names and offsets (for example mAttackTimer at 0x238, mDestroyTimer at 0x258, mFreezeCount at 0x290, mMoneyCount at 0x294, mHappyCount at 0x298, mUnhappyCount at 0x29c, mpOwnerCity at 0x1f0, mIsOn at 0x1f4, mbIrradiated at 0x230). Weapon attribute table with mpSpaceBeamWeapon at 0x694, mpSpaceDefenseMissileWeapon at 0x698 and mpSpaceTurretFlak at 0x69c.
- Trust: verified in code (functions read). Field names come from the attribute table strings in the file, so they are reliable as names. Offsets are as given in the table. Not tried in game.
- Review note: Merged with the City capture by damage finding and the space economy tuning finding (same function 00bcf6f0). Read TakeDamage. Corrected: the fought-enemy relationship event 0x526e501 and the attack timer effect run in game mode 0x1654c04, not in the space mode (0x1654c05) where the capture formula runs. The capture formula (only in mode 0x1654c05 on certain planet states) is damage * CityCaptureFactor * lerp(lo,hi, numBuildings/12) via F00be9b20; ordinary damage falls through to TakeDamageBase. The Building pointer is this-0x120; field offsets in the attribute table are for the Building object. The tuning singleton getter (FUN_0102f810) has no address in the data, so the tuning values (GetSpaceCombatTuning at 0x01029940 was not read) cannot be hooked from this finding alone.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| BldCombatant::TakeDamage | 0x00bcf6f0 | 0x00bcf860 | equivalent | src/game/SPGonzago/SPBuildings.cpp:2890 |

**Building freeze counter**

- What the game does: A building has a freeze count (field 0x290) that is changed by a function that adds a delta to a counter (the decompile names it cTribeTool::bcc7e0; the TSV names it cBuilding::ChangeFreezeCount). The count is saved with the building and read by the building's behavior. A freeze count above zero is used to disable building actions, per the attribute table.
- What a mod could do: Freeze or unfreeze buildings from a mod, for example for a scripted event.
- Luau API suggested: `game.building(id):freeze(delta)`
- Access: write-field, call. Value: medium. Difficulty: easy.
- Data: mFreezeCount at building offset 0x290 and weapon offset 0x684.
- Trust: verified in code (functions read). The dev name and the source comment disagree on which class owns this. What a freeze does is inferred from the field name, not traced in full. Not tried in game.
- Review note: Read bcc7e0: adds delta to the int at this+0x290 through bcc760 (matches mFreezeCount at 0x290 in the building table). Effect of a freeze count not traced.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cBuilding::ChangeFreezeCount | 0x00bcc7e0 | 0x00bcc950 | exact | src/game/SPGonzago/SPBuildings.cpp:1794 |

**Building save-data attribute table**

- What the game does: The building code builds a table of attributes with a name, a hash ID, an offset and read and write functions for each. Buildings save mIsOn, mpOwnerCity, mEvents, the attack and destroy timers, connected and effectiveness values, the freeze count, money, happy and unhappy counts, the normal model key, and an irradiated flag. Weapons save their city, weapon and turret references, the hit sphere and the facing target. This table is the save format for these objects.
- What a mod could do: Read the saved fields of any building, or add a new field to a mod's save data using the same pattern.
- Luau API suggested: `game.building(id):get('mHappyCount'); game.building(id):set('mFreezeCount', 0)`
- Access: read-field, write-field. Value: medium. Difficulty: medium.
- Data: Attribute names: mIsOn (0x02416eb8), mpOwnerCity (0x02416ebb), mEvents, mAttackTimer, mDestroyTimer, mConnected, mEffectiveness, mFreezeCount, mMoneyCount, mHappyCount, mUnhappyCount, mNormalModelKey, mbIrradiated. Weapon attributes: mpCity, mpWeapon, mpCivTurretWeapon, mpSpaceBeamWeapon, mpSpaceDefenseMissileWeapon, mpSpaceTurretFlak, mDestroyTimer, mFreezeCount, mpHitSphere, mpFacingTarget.
- Trust: verified in code (functions read). The name-to-offset pairs are from the table. The attribute IDs are hashes. Not tried in game.
- Review note: Read both ADD_ATTR tables: names, hashes and offsets match the finding (Building 0x1f4 mIsOn ... 0x29c, Weapons 0x688.. 0x6a4). The tables are the save/text attribute registry; adding one's own field to this table is not shown by the code and the 'add a field' use was unsupported. Reading building fields needs a building pointer.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| $E417 | 0x0132abc0 | 0x0132abc0 | exact | src/game/SPGonzago/SPBuildings.cpp:3502 |
| $E438 | 0x0132b1f0 | 0x0132b1f0 | exact | src/game/SPGonzago/SPBuildings.cpp:3520 |

**City snapshot**

- What the game does: CityData::Update copies a city's state from the live city object: position and orientation, a building count from two vector sizes, a threat level from a query, a value from a float field, and the list of vehicles and buildings from action-circle slots (up to 14 slots). A cSummary records and appends city records.
- What a mod could do: Read a city's state (threat, buildings, vehicles, position) without touching the live city.
- Luau API suggested: `game.city(id).state()`
- Access: read-field, call. Value: medium. Difficulty: medium.
- Data: City data fields: mPos, mOri, u20 (buildings), u24, threat level, f3c, u38, mBuildings list. Action-circle size 14.
- Trust: verified in code (functions read). AddCity's dev name does not match its body (the body adds a record to a summary list). Field meanings are partly guessed. Not tried in the game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityData::Update | 0x00ff2810 | 0x00ff26c0 | equivalent | src/game/SPGonzago/SPPlanetSim.cpp:2950 |
| SP::cCityData::cCityData | 0x00ff23b0 | 0x00ff2260 | equivalent | src/game/SPGonzago/SPPlanetSim.cpp:2817 |
| SP::cCivData::AddCity | 0x00ff2c70 | 0x00ff2b20 | exact | src/game/SPGonzago/SPPlanetSim.cpp:3068 |

**City summary: building list, values and tallies**

- What the game does: CitySummary holds a city's id, owner, radius, building list and vectors. FUN_00ff3220 builds it from a city: it copies the owner and radius, assigns the vectors, then sums each city-data record into two tallies by popcount of its flag byte. cCityData::AddValue adds a delta to its value and clamps it at zero. FUN_00ff34c0 creates an empty summary with a given radius and allocates an id from the star manager.
- What a mod could do: Read a city's owner, radius and building counts, or change a city-data value.
- Luau API suggested: `game.city.summary(id) -> {owner, radius, buildings}`
- Access: read-field, write-field, call. Value: medium. Difficulty: medium.
- Data: cCity fields mModelMap, mField40 (owner), mField98 (radius); cCityData mValue (clamped at 0), mName bits
- Trust: verified by name only (function bodies not read). Tally meanings (A and B) are inferred from the popcount use.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00ff3220 (build city summary) | 0x00ff3220 | 0x00ff30d0 | equivalent | src/game/SPGonzago/_at_00ff0000.cpp:601 |
| FUN_00ff34c0 (empty summary with radius) | 0x00ff34c0 | 0x00ff3370 | exact | src/game/SPGonzago/_at_00ff0000.cpp:710 |
| cCityData::AddValue | 0x00ff0350 | 0x00ff0200 | exact | src/game/SPGonzago/_at_00ff0000.cpp:442 |

**Model index lookup for buildings**

- What the game does: sGetIndexFromModelType looks up a model type in a table of 16 stored model keys and returns its index.
- What a mod could do: Map a building model to a stored slot, for mods that add building types to the table.
- Luau API suggested: `game.buildingModelIndex(key)`
- Access: call. Value: low. Difficulty: easy.
- Data: Table sStoredModelKeys with 16 entries.
- Trust: verified in code (functions read). The table is not filled in this file. Not tried in the game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| sGetIndexFromModelType | 0x00ff03d0 | 0x00ff0280 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2217 |

**Turrets, buildings and city removal**

- What the game does: GetNumTurrets counts turret bits in a mask. RemoveTurret clears the lowest turret bit and reduces the building count if a bit was cleared. GetNumBuildings returns the count. GetPercent returns a per-mille value for city population to buildings. EraseCity removes a city from a civ, EraseVehicle removes a value entry, and ReduceSize is in a slice.
- What a mod could do: Remove a turret from a city, read turret and building counts, or remove a city from a civ.
- Luau API suggested: `game.city(id).removeTurret() ; game.civ(id).eraseCity(index)`
- Access: call, write-field. Value: medium. Difficulty: medium.
- Data: Turret mask (bit count), building count field, value field at +0x20.
- Trust: verified in code (functions read). GetPercent's source line was not checked. Removing a city does not show how the rest of the game is told. Not tried in the game.
- Review note: Read GetNumTurrets, RemoveTurret, GetNumBuildings, EraseCity, EraseValue. RemoveTurret clears the lowest set bit and decrements mNumBuildings; GetNumBuildings returns mNumBuildings minus turret bits (not just the count field). EraseCity deletes the city and swaps in the last (no notification to the game). These are the planet-sim save-data copies (cCityData/cCivData), not live objects.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCityData::GetNumTurrets | 0x00ff0760 | 0x00ff0610 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2340 |
| SP::cCityData::RemoveTurret | 0x00ff07e0 | 0x00ff0690 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2360 |
| SP::cCityData::GetNumBuildings | 0x00ff0870 | 0x00ff0720 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2372 |
| SP::cCityData::GetPercent | 0x00ff0400 | 0x00ff02b0 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2231 |
| SP::cCivData::EraseCity | 0x00ff1fb0 | 0x00ff1e60 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2729 |
| SP::cCivData::EraseVehicle | 0x00ff1ff0 | 0x00ff1ea0 | exact | src/game/SPGonzago/SPPlanetSim.cpp:2741 |
| SP::cCityData::ReduceSize | 0x00ff1da0 | 0x00ff1c50 | exact | match/slices/s00ff1da0/s00ff1da0.cpp |

**Owner records: wandering and city flags**

- What the game does: cOwnerT holds the owner data shared by buildings and creatures: the owner city, the owner civilization, city flags and model keys. GetNextWanderNode picks the next wander node with a random roll (0.33 threshold for mode 0). RemoveOwner and RemoveOwnerFull clear the owner state. FUN_00bcd970 checks a planet point for nearby bodies in a distance window (planet-relative distance plus 2.0).
- What a mod could do: Read which city owns a building, change a building's owner, or control wander behavior.
- Luau API suggested: `game.building(id).owner_city; game.building(id):set_owner(city)`
- Access: read-field, write-field, call. Value: medium. Difficulty: medium.
- Data: Wander roll threshold 0.33. Owner civilization and owner city fields on the owner record (+0x34 offsets used by the owner helpers).
- Trust: verified by name only (function bodies not read). The owner helpers operate on untyped offsets, so the exact field names are not confirmed. Not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00bcd970 (planet point distance check) | 0x00bcd970 | 0x00bcdae0 | exact | src/game/SPGonzago/SPBuildings.cpp:2318 |
| FUN_00bcd450 (combatant serializer hook) | 0x00bcd450 | 0x00bcd5c0 | exact | src/game/SPGonzago/SPBuildings.cpp:2120 |

**Space citizens get weaponry level from their empire**

- What the game does: cSPCreatureCitizen::Init, in space mode, finds the empire for the citizen's empire id and reads that empire's weaponry level, then calls a level setter with it. Outside space mode the level is zero.
- What a mod could do: Give citizens a higher weaponry level by changing the empire's weaponry, or read the level a citizen was given.
- Luau API suggested: `game.citizen(id).weaponryLevel`
- Access: read-field, call. Value: medium. Difficulty: medium.
- Data: Space mode id 0x01654c05 (kSpaceMode); empire id from the citizen data
- Trust: verified by name only (function bodies not read). The weaponry level function (not in this batch) was not read.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| cSPCreatureCitizen::Init | 0x00bd2310 | 0x00bd2460 | exact | src/game/SPGonzago/_at_00bd0000.cpp:946 |

**Mind erase tool and global mind erase**

- What the game does: cSPMindEraseToolStrategy::DoToolAction (after the shared beam path) finds an empire city near the target position in the noun manager's city vector and adds an erased-city record with the position and effect height. The global mind erase strategy runs on start (equivalent). This is how a city is erased from the empire.
- What a mod could do: Erase cities from a script; read which cities have been mind-erased; change the effect height.
- Luau API suggested: `game.empire.eraseCity(pos, height)`
- Access: write-field, call, event. Value: medium. Difficulty: medium.
- Data: City vector keys 0x00cd7d10, 0x00d3d420, 0x00acdff0, 0x00b1e500, 0x018c43e8 (GetGameDataVector); erased city record type tErasedCityRecord.
- Trust: verified in code (functions read). Lookup key meanings not confirmed. Not tested in game.
- Review note: Read DoToolAction: finds a city near the target in the type 0x018c43e8 list and appends an erased-city record (position, effect height). Space-stage tool.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cSPMindEraseToolStrategy::DoToolAction | 0x0105bd20 | 0x0105bcf0 | exact | src/game/SPGonzago/SPToolStrategies.cpp:5347 |
| SP::cSPGlobalMindEraseToolStrategy::StartTool | 0x01059040 | 0x01059010 | equivalent | src/game/SPGonzago/SPToolStrategies.cpp:4496 |

**Cities picked by noun type and assigned alignment**

- What the game does: FUN_00b9a4d0 walks the game-data nouns of type 0xd18d25cd and assigns each matching city an alignment from a helper call, sets its key, and sets a width from FUN_00b93550. FUN_00b98f00 picks a random noun of type 0x91fe517b with 0xd8c67022 and returns its position; the index comes from an app property (0x508662a) when valid, else random.
- What a mod could do: Choose which city noun gets an alignment, or force the spawn point chosen for a new settlement by setting the app property.
- Luau API suggested: `game.spawnPoint.pick() ; game.setting('spawn.index', n)`
- Access: read-field, write-field, tuning. Value: medium. Difficulty: medium.
- Data: Noun type 0xd18d25cd; spawn noun type 0x91fe517b / 0xd8c67022; app property 0x508662a
- Trust: verified by name only (function bodies not read). Equivalent. The meaning of the noun type ids is inferred.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| FUN_00b9a4d0 (assign city alignment) | 0x00b9a4d0 | 0x00b9a620 | exact | src/game/SPGonzago/_at_00b90000.cpp:4735 |
| FUN_00b98f00 (pick spawn object) | 0x00b98f00 | 0x00b99050 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4590 |

**New civ city created with random population and wealth**

- What the game does: CreateCivCity makes a city for a request. It picks a population from g_1688888 to g_1688884 (the population min and max loaded by FUN_00b969e0) and a wealth value between g_1688880 and g_168887c, then creates the civ and city, sets the tribe type, applies the request, and moves the city onto the terrain sphere. It also cancels a pending order when the player's flag is set.
- What a mod could do: Change the population and wealth of new cities, or hook city creation to set their starting state.
- Luau API suggested: `ribosome.on('city.created', fn(city)) ; game.city(id).info`
- Access: call, tuning, write-field. Value: medium. Difficulty: medium.
- Data: Population and wealth ranges from the tuning values above; SimSingleton city info list (CityInfo with continent, npc flag, nearby water within 70)
- Trust: verified in code (functions read). Equivalent, not exact. The city info water search radius (70) is read from code. Not tested in game.
- Review note: Read CreateCivCity: draws two random values from global ranges (g_1688888..g_1688884 integer, g_1688880..g_168887c double) and passes them to FUN_00be8680; calling them population and wealth is inferred. It has two branches (the tribe-conversion branch when the civ mode flag29==1, else the first city). The 'cancels pending order when the player flag is set' claim is garbled in the decompile.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CreateCivCity | 0x00b99ed0 | 0x00b9a020 | equivalent | src/game/SPGonzago/_at_00b90000.cpp:4632 |
| FUN_00b9a8d0 (record city info) | 0x00b9a8d0 | 0x00b9aa20 | exact | src/game/SPGonzago/_at_00b90000.cpp:4874 |

**CStub accumulator scaled by terrain mode and civ flags**

- What the game does: CStub::FUN_00befd80 adds an amount to an accumulator, capped at a maximum. The amount is scaled by the terrain sphere index (0, 1, 2) and by two flags (the civ's flag at +0x8d and the stub's own flag at +0x8a), giving multipliers of 0.2, 0.4, 0.8 or 1.2 depending on the combination. Only applies when a flag is set and the amount is positive.
- What a mod could do: Read the accumulated value, or change the multipliers to tune how fast a civ builds up this meter.
- Luau API suggested: `game.civ(id).meter.add(amount)`
- Access: read-field, write-field, tuning. Value: low. Difficulty: medium.
- Data: Accumulator field +0x98; cap constant kAccumulatorCap; flags +0x8d (civ), +0x8a (self), +0x89
- Trust: verified in code (functions read). Purpose of this meter (resource, influence or other) is not named in the code. Equivalent, not exact.
- Review note: Read the start of FUN_00befd80: scaling by terrain sphere index (0 -> 0.4, 1 -> 0.8, 2 -> 1.2 for civ flag set and own flag clear; other combinations not read) and the civ byte at +0x8d / own +0x8a. The 0.2 factor was not seen.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CStub::FUN_00befd80 | 0x00befd80 | 0x00befed0 | equivalent | src/game/SPGonzago/_at_00be0000.cpp:2182 |

**Stub lookups for city position and nearest position**

- What the game does: CStub::FUN_00befee0 finds a position close to a point and skips one index. FUN_00beff90 returns a flag for a specialty match. SimSingletonAccessor returns the Sim singleton's field (created on first use).
- What a mod could do: Find the nearest stub-like point to an object, or read the sim singleton.
- Luau API suggested: `game.sim.singleton()`
- Access: call. Value: low. Difficulty: easy.
- Data: Sim singleton allocation tag 'Simulator/SimSingleton'
- Trust: not checked against the source. Partial meaning of the return values.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| CStub::FUN_00befee0 | 0x00befee0 | 0x00bf0030 | exact | src/game/SPGonzago/_at_00be0000.cpp:2227 |
| CStub::FUN_00beff90 | 0x00beff90 | 0x00bf00d0 | exact | src/game/SPGonzago/_at_00be0000.cpp:2247 |
| SimSingletonAccessor | 0x00befd30 | 0x00befe80 | exact | src/game/SPGonzago/_at_00be0000.cpp:2168 |

### Cheats and debug tools

Debug commands that already exist in the game and could be exposed as they are.

**City-mode cheat commands: show paths, set vehicle weapons, make trade routes**

- What the game does: Three command objects are registered by the civ-mode strategy. Toggle show paths calls the vehicle view's show-paths toggle. Set vehicle weapons takes a named argument, looks it up in the parser, and calls the debug weapon change for the vehicle. Make trade routes is described above. The destructor unregisters all three from the cheat manager.
- What a mod could do: Run the path-graph toggle, swap a vehicle's weapons by name, or make trade routes from a script or test harness.
- Luau API suggested: `game.cheats.run('setVehicleWeapons', name) ; game.cheats.run('toggleShowPaths')`
- Access: call. Value: low. Difficulty: easy.
- Data: Show-paths call target: cVehicleView::ToggleShowPaths at 0x00e94a00 (address from the source declarations); weapon change target: cVehicle::DebugChangeWeapons at 0x00cac1a0 (address from source declarations).
- Trust: not checked against the source. Command name strings are not in this batch. Read from code only; not tried in game.
- Review note: Not opened; kept as given by the first pass.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCommandToggleShowPaths::Execute | 0x00cedff0 | 0x00cee150 | exact | src/game/SPGonzago/SPCityGameCheatManager.cpp:102 |
| SP::cCommandSetVehicleWeapons::Execute | 0x00cee010 | 0x00cee170 | exact | src/game/SPGonzago/SPCityGameCheatManager.cpp:108 |
| Simulator::cCivModeStrategy::cCivModeStrategy (registers the commands) | 0x00cee130 | 0x00cee290 | exact | src/game/SPGonzago/SPCityGameCheatManager.cpp:129 |
| SP::cCityGameCheatManager::~cCityGameCheatManager | 0x00cee060 | 0x00cee1c0 | exact | src/game/SPGonzago/SPCityGameCheatManager.cpp:120 |

**Cheat input commands for motives, vehicles, path graph and ID colors**

- What the game does: cCheatObject::BindCheatHandlers registers thirteen input commands with the game input manager (ids 0x1f40 to 0x1f4d) under the names CheatObjectMaxOutVehicles, CheatObjectShowIdColors, CheatObjectTogglePathGraph, CheatObjectMotiveAll/Happiness/Entertainment/Health/Energy/Hunger, CheatObjectSetMotivesMid/Max/Min, CheatObjectShowHappinessWindow and CheatObjectSetMotives. It also registers three message handler ids (0x2a650a0, 0x1a0219e, 0x2a650a1) with the message server. Four menu builders fill the city input strategy's node menus with these commands (set motives min/max/mid; motives energy/entertainment/happiness/all; hunger/energy/health/all; and the top menu with set motives, happiness window, toggle id and max vehicles, plus show id colors for one object type).
- What a mod could do: Set a citizen's motives (hunger, energy, health, happiness, entertainment) from a script, or open the happiness window. A mod could listen for the cheat message ids to run its own debug actions.
- Luau API suggested: `game.cheats.run('CheatObjectSetMotivesMax') ; ribosome.on('cheat.motives', fn)`
- Access: call, message, hook. Value: low. Difficulty: easy.
- Data: Input ids 0x1f40 through 0x1f4d; message ids 0x2a650a0, 0x1a0219e, 0x2a650a1; cheat strings in SPCheatObject.cpp (g_1468134 "CheatObjectMaxOutVehicles", g_1468150 "CheatObjectShowIdColors", g_1468168 "CheatObjectTogglePathGraph", g_1468184 "CheatObjectMotiveAll", g_146819c "CheatObjectMotiveHappiness", g_14681b8 "CheatObjectMotiveEntertainment", g_14681d8 "CheatObjectMotiveHealth", g_14681f0 "CheatObjectMotiveEnergy", g_1468208 "CheatObjectMotiveHunger", g_1468220 "CheatObjectSetMotivesMid", g_146823c "CheatObjectSetMotivesMax", g_1468258 "CheatObjectSetMotivesMin", g_1468274 "CheatObjectShowHappinessWindow", g_1468294 "CheatObjectSetMotives"). Debug menu titles: "Set Creature Motives", "Max Out Vehicles", "Toggle Id", "All", "Min", "Mid", "Max".
- Trust: verified in code (functions read). These are debug features in the shipped game, reachable from its own menus. The meaning of 0x1f40 to 0x1f4d as input ids is taken from the code. Read from code only; not tried in game.
- Review note: BindCheatHandlers registers 13 commands (ids 0x1f40..0x1f4d) and the menu builders (e.g. FUN_00bd68c0) fill the input strategy nodes: matches. The cheats are vestigial and affect motives of a city.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cCheatObject::BindCheatHandlers | 0x00bd6c60 | 0x00bd6db0 | exact | src/game/SPGonzago/SPCheatObject.cpp:408 |
| cCheatObject menu: set motives min/max/mid (FUN_00bd68c0) | 0x00bd68c0 | 0x00bd6a10 | exact | src/game/SPGonzago/SPCity.cpp:5247 |
| cCheatObject menu: motive all/energy/entertainment/happiness (FUN_00bd6940) | 0x00bd6940 | 0x00bd6a90 | exact | src/game/SPGonzago/SPCity.cpp:5257 |
| cCheatObject menu: hunger/energy/health/all (FUN_00bd69d0) | 0x00bd69d0 | 0x00bd6b20 | exact | src/game/SPGonzago/SPCity.cpp:5268 |
| cCheatObject top menu (FUN_00bd6e00) | 0x00bd6e00 | 0x00bd6f50 | exact | src/game/SPGonzago/SPCity.cpp:5279 |

**Toggle vehicle path display**

- What the game does: ToggleShowPaths flips a global flag gShowVehiclePaths, which turns path drawing on or off.
- What a mod could do: Show unit paths for debugging AI, or add a hotkey for it.
- Luau API suggested: `game.debug.toggleVehiclePaths()`
- Access: call. Value: low. Difficulty: easy.
- Data: gShowVehiclePaths global
- Trust: verified in code (functions read). Code reading only; not tried in game.
- Review note: Not read in detail; consistent with a global debug toggle.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicleView::ToggleShowPaths | 0x00e94a00 | 0x00e949e0 | exact | src/game/SPGonzago/SPVehicleView.cpp:1018 |

**Debug tooltip and debug weapon change**

- What the game does: GetDebugToolTip builds a debug string for a vehicle, including lines such as Goal Blocked and Waiting for Path. DebugChangeWeapons is a debug helper that swaps a vehicle's weapons.
- What a mod could do: Show live AI state in a debug overlay, or swap weapons for testing.
- Luau API suggested: `vehicle.debugText()`
- Access: call. Value: low. Difficulty: easy.
- Data: Debug strings "==Goal Blocked==" and "==Waiting for Path=="
- Trust: verified in code (functions read). Whether these are reachable in a retail build is not confirmed. Code reading only; not tried in game.
- Review note: Not opened; judged from the first-pass text.

| Function | Spore | GA | Status | Source |
|---|---|---|---|---|
| SP::cVehicle::GetDebugToolTip | 0x00ca95c0 | 0x00ca9760 | exact | src/game/SPGonzago/SPVehicle.cpp:6325 |
| SP::cVehicle::DebugChangeWeapons | 0x00cac1a0 | 0x00cac340 | equivalent | - |
### Not useful for mods

- Alliance and target-city helpers (FindTargetCity, HasAllyCiv): merged into the diplomacy action table finding above.
- Relationship events recorded by diplomacy: merged into the diplomacy action table finding above (event weights are listed there).
- Cheat string run at city-stage shutdown: a single debug string sent at shutdown, with no use for a modder.
- Civ-mode and city-mode UI state checks: vague helper checks on timers and walls, not specific or usable, and not matched with their source.
- Save-format writers for civ, city and building records: save writers for the planet-sim records, nothing a script can use and hard to hook safely.
- Ban-mode pick priorities: no source cited beyond a slice and no concrete mod use.
- Vehicle save format and property lookup at 0x00bcd250: in the buildings file, unclear what it is and no use for a modder.
- Find a vehicle by its object id (cVehicle::Find): a component and interface lookup by key within one vehicle, not a find-vehicle-by-id, so a modder cannot use it.
