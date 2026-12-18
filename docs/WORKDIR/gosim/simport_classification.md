# Sim port classification -- Personal build onto GO client v2026.12.3 (481526c51)

Written 12/12/2026 by the sim-port agent. Source data: scratchpad/simport/{census.txt,classes.txt,mergestat.txt}.

## How the diff was made
- Our tree's simulation is NOT a GO 12.2 tree. Searching GO's history for the version closest to ours gives
  x64-dev `main` of 25/09/2026, `e8284000b` (14 sample sim files: AIPathfind ours-vs-base 17 lines, Weapon 41,
  AIUpdate 47, Object 56). So "ours = e8284000b + Android/Flux patches", and the port is a 3-way merge
  base=e8284000b, ours=v20-work, theirs=481526c51 (all trees normalised to LF).
- Between base and 12.3 GO took ~4 months of TheSuperHackers upstream (merge 998f337e67): Lib/BaseDefines,
  GameMath routing (WWMath::Sqrtf/Pow/Ceilf/Div_Safe), Coord/Region API renames, pathfinder split into
  Pathfinder/*.cpp, files moved from GeneralsMD into Core, plus GO's own 60 Hz base-frame rewrite and 12.x fixes.
- Sim set = Core/GameEngine/{Include,Source}/{GameLogic,Common}, GeneralsMD/Code/GameEngine/{Include,Source}/{GameLogic,Common},
  Core/Libraries/Source/WWVegas/WWMath, Core/Libraries/Source/Lib (new), Core/Libraries/Include.
  States in the sim set: 396 same, 227 take-theirs (we never changed them), 217 need a merge (120 with conflicts,
  497 conflict hunks; GameLogic.cpp alone 127), 84 new in GO, 23 moved away by GO, 10 added on both sides,
  51 keep-ours (GO did not change them), 60 ours-only (Flux GX* files, ZH copies of INI parsers).

## Classes
- (A) simulation, must equal GO 12.3: GameLogic/** (both Core and GeneralsMD), Common sim parts (INI parsers,
  Thing/ThingTemplate, RTS/*, RandomValue, DamageFX, Dict, NameKeyGenerator, StateMachine, Module, KindOf,
  GlobalData, MultiplayerSettings, Xfer*, GameCommon, BuildAssistant, Upgrade, SaveGame, FunctionLexicon),
  WWMath, Lib (BaseType/Coord/Region/trig/BaseDefines/BaseFunctions). Plus outside the set:
  Core/GameEngine/Source/GameNetwork/GameInfo.cpp (CH/AO keys, slot/colour parse).
- (B) network/UI/platform, leave ours: audio, FramePacer/FrameRateLimit, preferences, GameLOD, file system /
  archives (GO-pack filter), Debug/StackDump/registry, GOUIColors, LocalApi*, Stats*, WorkerProcess, Radar,
  CommandLine, GameMain/GameEngine main loop, version, MiniLog/PerfTimer, GameMemory pools.
- (C) Android/Flux patches inside (A) files, merged by hand: 161 changed sim files carry GX lines that the base lacks
  (C(n) = count). Main ones: Recorder.cpp (replay crc lines, -gxCrcEveryFrame), GameLogic.cpp (crc
  diagnostics, [GX-NET] lines), GlobalData.cpp (gx_pc_compat, personal crossplay -- left exactly as is),
  GameState.cpp (.gxspeed), XferCRC (capture hook), INI.cpp, ArchiveFileSystem (B+C).

## Per-file list (class state [C(n)] path)
A both_new GeneralsMD/Code/GameEngine/Source/GameLogic/System/GenOnlineBotBridge.cpp
A go_deleted Core/Libraries/Source/WWVegas/WWMath/wwmathids.h
A go_deleted GeneralsMD/Code/GameEngine/Include/Common/BezierSegment.h
A go_deleted GeneralsMD/Code/GameEngine/Include/Common/MessageStream.h
A go_deleted GeneralsMD/Code/GameEngine/Include/Common/ThingTemplate.h
A go_deleted GeneralsMD/Code/GameEngine/Include/GameLogic/SidesList.h
A go_deleted GeneralsMD/Code/GameEngine/Source/Common/Bezier/BezFwdIterator.cpp
A go_deleted GeneralsMD/Code/GameEngine/Source/Common/Bezier/BezierSegment.cpp
A go_deleted GeneralsMD/Code/GameEngine/Source/GameLogic/Map/TerrainLogic.cpp
A go_deleted C(1) Core/Libraries/Include/Lib/PathUtil.h
A go_deleted C(1) Core/Libraries/Include/Lib/trig.h
A go_deleted C(1) GeneralsMD/Code/GameEngine/Source/Common/MessageStream.cpp
A go_deleted C(2) GeneralsMD/Code/GameEngine/Source/Common/System/Trig.cpp
A go_deleted C(3) GeneralsMD/Code/GameEngine/Source/GameLogic/Map/SidesList.cpp
A go_deleted C(4) GeneralsMD/Code/GameEngine/Source/Common/Thing/ThingTemplate.cpp
A go_deleted C(5) Core/Libraries/Include/Lib/BaseType.h
A go_new Core/GameEngine/Include/Common/BezFwdIterator.h
A go_new Core/GameEngine/Include/Common/BezierSegment.h
A go_new Core/GameEngine/Include/Common/DamageFX.h
A go_new Core/GameEngine/Include/Common/Dict.h
A go_new Core/GameEngine/Include/Common/DiscreteCircle.h
A go_new Core/GameEngine/Include/Common/MessageStream.h
A go_new Core/GameEngine/Include/Common/TerrainTypes.h
A go_new Core/GameEngine/Include/Common/ThingTemplate.h
A go_new Core/GameEngine/Include/Common/WorkingDirectory.h
A go_new Core/GameEngine/Include/GameLogic/GameMode.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/Path.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/PathNode.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/PathfindCell.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/PathfindCellInfo.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/PathfindCellList.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/PathfindConstants.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/PathfindLayer.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/PathfindZoneManager.h
A go_new Core/GameEngine/Include/GameLogic/Pathfinder/ZoneBlock.h
A go_new Core/GameEngine/Include/GameLogic/PolygonTrigger.h
A go_new Core/GameEngine/Include/GameLogic/SidesList.h
A go_new Core/GameEngine/Include/GameLogic/TerrainLogic.h
A go_new Core/GameEngine/Source/Common/Bezier/BezFwdIterator.cpp
A go_new Core/GameEngine/Source/Common/Bezier/BezierSegment.cpp
A go_new Core/GameEngine/Source/Common/DamageFX.cpp
A go_new Core/GameEngine/Source/Common/Dict.cpp
A go_new Core/GameEngine/Source/Common/DiscreteCircle.cpp
A go_new Core/GameEngine/Source/Common/MessageStream.cpp
A go_new Core/GameEngine/Source/Common/TerrainTypes.cpp
A go_new Core/GameEngine/Source/Common/Thing/ThingTemplate.cpp
A go_new Core/GameEngine/Source/Common/WorkingDirectory.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/Path.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/PathNode.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/PathfindCell.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/PathfindCellInfo.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/PathfindCellList.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/PathfindConstants.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/PathfindLayer.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/PathfindZoneManager.cpp
A go_new Core/GameEngine/Source/GameLogic/AI/Pathfinder/ZoneBlock.cpp
A go_new Core/GameEngine/Source/GameLogic/Map/PolygonTrigger.cpp
A go_new Core/GameEngine/Source/GameLogic/Map/SidesList.cpp
A go_new Core/GameEngine/Source/GameLogic/Map/TerrainLogic.cpp
A go_new Core/Libraries/Source/Lib/CMakeLists.txt
A go_new Core/Libraries/Source/Lib/Debug.cpp
A go_new Core/Libraries/Source/Lib/Include/AdaptiveQualityLevels.h
A go_new Core/Libraries/Source/Lib/Include/Lib/BaseDefines.h
A go_new Core/Libraries/Source/Lib/Include/Lib/BaseFunctions.h
A go_new Core/Libraries/Source/Lib/Include/Lib/BaseType.h
A go_new Core/Libraries/Source/Lib/Include/Lib/Coord2D.h
A go_new Core/Libraries/Source/Lib/Include/Lib/Coord3D.h
A go_new Core/Libraries/Source/Lib/Include/Lib/Debug.h
A go_new Core/Libraries/Source/Lib/Include/Lib/ICoord2D.h
A go_new Core/Libraries/Source/Lib/Include/Lib/ICoord3D.h
A go_new Core/Libraries/Source/Lib/Include/Lib/IRegion2D.h
A go_new Core/Libraries/Source/Lib/Include/Lib/IRegion3D.h
A go_new Core/Libraries/Source/Lib/Include/Lib/PathUtil.h
A go_new Core/Libraries/Source/Lib/Include/Lib/RGBColor.h
A go_new Core/Libraries/Source/Lib/Include/Lib/RealRange.h
A go_new Core/Libraries/Source/Lib/Include/Lib/Region2D.h
A go_new Core/Libraries/Source/Lib/Include/Lib/Region3D.h
A go_new Core/Libraries/Source/Lib/Include/Lib/trig.h
A go_new Core/Libraries/Source/Lib/Include/Precompiled/BaseAlgorithm.h
A go_new Core/Libraries/Source/Lib/Include/Precompiled/BaseMacros.h
A go_new Core/Libraries/Source/Lib/Include/Precompiled/BasePragmas.h
A go_new Core/Libraries/Source/Lib/Include/Precompiled/BasePrecomp.h
A go_new Core/Libraries/Source/Lib/Include/Precompiled/BaseTypes.h
A go_new Core/Libraries/Source/Lib/Trig.cpp
A go_new Core/Libraries/Source/WWVegas/WWMath/legacyd3dmatrix.h
A keep_ours Core/GameEngine/Include/Common/AudioEventRTS.h
A keep_ours Core/GameEngine/Include/Common/AudioRequest.h
A keep_ours Core/GameEngine/Include/Common/DynamicAudioEventInfo.h
A keep_ours Core/GameEngine/Include/Common/GameMusic.h
A keep_ours Core/GameEngine/Include/Common/GameSounds.h
A keep_ours Core/GameEngine/Source/Common/INI/INIAiData.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIAnimation.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INICommandButton.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INICommandSet.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INICrate.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIDamageFX.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIGameData.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIMapData.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIModel.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIObject.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INISpecialPower.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INITerrain.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INITerrainBridge.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INITerrainRoad.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIUpgrade.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIWater.cpp
A keep_ours Core/GameEngine/Source/Common/INI/INIWeapon.cpp
A keep_ours Core/Libraries/Source/WWVegas/WWMath/vp.cpp
A keep_ours GeneralsMD/Code/GameEngine/Include/Common/BitFlags.h
A keep_ours GeneralsMD/Code/GameEngine/Include/Common/BitFlagsIO.h
A keep_ours GeneralsMD/Code/GameEngine/Include/Common/Geometry.h
A keep_ours GeneralsMD/Code/GameEngine/Include/Common/SpecialPowerMaskType.h
A keep_ours GeneralsMD/Code/GameEngine/Include/Common/Upgrade.h
A keep_ours GeneralsMD/Code/GameEngine/Include/GameLogic/ScriptActions.h
A keep_ours GeneralsMD/Code/GameEngine/Include/GameLogic/WeaponSetFlags.h
A keep_ours GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/OverchargeBehavior.cpp
A keep_ours GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/PoisonedBehavior.cpp
A keep_ours GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/RebuildHoleBehavior.cpp
A keep_ours GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Collide/CrateCollide/CrateCollide.cpp
A keep_ours GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Damage/TransitionDamageFX.cpp
A keep_ours GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/BaseRenerateUpdate.cpp
A keep_ours GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/LaserUpdate.cpp
A keep_ours C(1) Core/GameEngine/Source/Common/System/RAMFile.cpp
A keep_ours C(1) GeneralsMD/Code/GameEngine/Include/Common/BattleHonors.h
A keep_ours C(1) GeneralsMD/Code/GameEngine/Include/Common/BuildAssistant.h
A keep_ours C(1) GeneralsMD/Code/GameEngine/Include/Common/INIException.h
A keep_ours C(1) GeneralsMD/Code/GameEngine/Include/GameLogic/FPUControl.h
A keep_ours C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/InstantDeathBehavior.cpp
A keep_ours C(3) GeneralsMD/Code/GameEngine/Include/Common/FunctionLexicon.h
A keep_ours C(3) GeneralsMD/Code/GameEngine/Source/Common/PartitionSolver.cpp
A keep_ours C(4) GeneralsMD/Code/GameEngine/Source/Common/RTS/Energy.cpp
A merge Core/GameEngine/Include/Common/AsciiString.h
A merge Core/GameEngine/Include/Common/CRCDebug.h
A merge Core/GameEngine/Include/Common/INI.h
A merge Core/GameEngine/Include/Common/ObjectStatusTypes.h
A merge Core/GameEngine/Include/Common/UnicodeString.h
A merge Core/GameEngine/Include/Common/Xfer.h
A merge Core/GameEngine/Include/GameLogic/AIPathfind.h
A merge Core/GameEngine/Source/Common/System/AsciiString.cpp
A merge Core/GameEngine/Source/Common/System/Xfer.cpp
A merge Core/GameEngine/Source/Common/System/XferLoad.cpp
A merge Core/GameEngine/Source/Common/System/XferSave.cpp
A merge Core/GameEngine/Source/GameLogic/System/Damage.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/Vector3i.h
A merge Core/Libraries/Source/WWVegas/WWMath/aabox.h
A merge Core/Libraries/Source/WWVegas/WWMath/aabtreecull.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/aabtreecull.h
A merge Core/Libraries/Source/WWVegas/WWMath/aaplane.h
A merge Core/Libraries/Source/WWVegas/WWMath/cardinalspline.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/castres.h
A merge Core/Libraries/Source/WWVegas/WWMath/catmullromspline.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmath.h
A merge Core/Libraries/Source/WWVegas/WWMath/colmathaabox.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmathaabox.h
A merge Core/Libraries/Source/WWVegas/WWMath/colmathaabtri.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmathfrustum.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmathfrustum.h
A merge Core/Libraries/Source/WWVegas/WWMath/colmathline.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmathobbobb.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmathobbox.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmathobbtri.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmathplane.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/colmathplane.h
A merge Core/Libraries/Source/WWVegas/WWMath/colmathsphere.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/cullsys.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/cullsys.h
A merge Core/Libraries/Source/WWVegas/WWMath/culltype.h
A merge Core/Libraries/Source/WWVegas/WWMath/curve.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/curve.h
A merge Core/Libraries/Source/WWVegas/WWMath/euler.h
A merge Core/Libraries/Source/WWVegas/WWMath/gridcull.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/gridcull.h
A merge Core/Libraries/Source/WWVegas/WWMath/hermitespline.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/lineseg.h
A merge Core/Libraries/Source/WWVegas/WWMath/lookuptable.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/lookuptable.h
A merge Core/Libraries/Source/WWVegas/WWMath/obbox.h
A merge Core/Libraries/Source/WWVegas/WWMath/ode.h
A merge Core/Libraries/Source/WWVegas/WWMath/plane.h
A merge Core/Libraries/Source/WWVegas/WWMath/quat.h
A merge Core/Libraries/Source/WWVegas/WWMath/sphere.h
A merge Core/Libraries/Source/WWVegas/WWMath/tcbspline.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/tri.h
A merge Core/Libraries/Source/WWVegas/WWMath/v3_rnd.h
A merge Core/Libraries/Source/WWVegas/WWMath/vector2.h
A merge Core/Libraries/Source/WWVegas/WWMath/vector2i.h
A merge Core/Libraries/Source/WWVegas/WWMath/vector4.h
A merge Core/Libraries/Source/WWVegas/WWMath/vehiclecurve.cpp
A merge Core/Libraries/Source/WWVegas/WWMath/vehiclecurve.h
A merge Core/Libraries/Source/WWVegas/WWMath/wwmath.cpp
A merge GeneralsMD/Code/GameEngine/Include/Common/DisabledTypes.h
A merge GeneralsMD/Code/GameEngine/Include/Common/GameState.h
A merge GeneralsMD/Code/GameEngine/Include/Common/ModelState.h
A merge GeneralsMD/Code/GameEngine/Include/Common/Recorder.h
A merge GeneralsMD/Code/GameEngine/Include/Common/TunnelTracker.h
A merge GeneralsMD/Code/GameEngine/Include/GameLogic/AI.h
A merge GeneralsMD/Code/GameEngine/Include/GameLogic/ArmorSet.h
A merge GeneralsMD/Code/GameEngine/Include/GameLogic/Locomotor.h
A merge GeneralsMD/Code/GameEngine/Include/GameLogic/Module/PhysicsUpdate.h
A merge GeneralsMD/Code/GameEngine/Include/GameLogic/Scripts.h
A merge GeneralsMD/Code/GameEngine/Source/Common/RTS/TunnelTracker.cpp
A merge GeneralsMD/Code/GameEngine/Source/Common/StateMachine.cpp
A merge GeneralsMD/Code/GameEngine/Source/Common/System/BuildAssistant.cpp
A merge GeneralsMD/Code/GameEngine/Source/Common/System/SaveGame/GameStateMap.cpp
A merge GeneralsMD/Code/GameEngine/Source/Common/System/Upgrade.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AIGroup.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AIPlayer.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AISkirmishPlayer.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AITNGuard.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/AI/TurretAI.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/AutoHealBehavior.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/BattleBusSlowDeathBehavior.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/PropagandaTowerBehavior.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Collide/FireWeaponCollide.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/TransportContain.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/TunnelContain.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/ExperienceTracker.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/ObjectCreationList.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SpecialPower/FireWeaponPower.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/DeliverPayloadAIUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/DeployStyleAIUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/DozerAIUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/RailroadGuideAIUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/WorkerAIUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/FireOCLAfterWeaponCooldownUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/HelicopterSlowDeathUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/MissileLauncherBuildingUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/NeutronMissileUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/ParticleUplinkCannonUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/SlavedUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/SpecialAbilityUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/StealthDetectorUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/StealthUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/WaveGuideUpdate.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/Object/WeaponSet.cpp
A merge GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/ScriptConditions.cpp
A merge C(1) Core/GameEngine/Include/GameLogic/Damage.h
A merge C(1) Core/GameEngine/Source/GameLogic/AI/AIPathfind.cpp
A merge C(1) Core/Libraries/Source/WWVegas/WWMath/CMakeLists.txt
A merge C(1) Core/Libraries/Source/WWVegas/WWMath/matrix3.h
A merge C(1) Core/Libraries/Source/WWVegas/WWMath/matrix4.h
A merge C(1) Core/Libraries/Source/WWVegas/WWMath/vector3.h
A merge C(1) GeneralsMD/Code/GameEngine/Include/Common/KindOf.h
A merge C(1) GeneralsMD/Code/GameEngine/Include/Common/NameKeyGenerator.h
A merge C(1) GeneralsMD/Code/GameEngine/Include/Common/Player.h
A merge C(1) GeneralsMD/Code/GameEngine/Include/GameLogic/AIStateMachine.h
A merge C(1) GeneralsMD/Code/GameEngine/Include/GameLogic/Module/BattlePlanUpdate.h
A merge C(1) GeneralsMD/Code/GameEngine/Include/GameLogic/Module/ParticleUplinkCannonUpdate.h
A merge C(1) GeneralsMD/Code/GameEngine/Include/GameLogic/Object.h
A merge C(1) GeneralsMD/Code/GameEngine/Include/GameLogic/ScriptEngine.h
A merge C(1) GeneralsMD/Code/GameEngine/Source/Common/MultiplayerSettings.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/Common/RTS/Science.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/Common/Thing/Module.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/DumbProjectileBehavior.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/MinefieldBehavior.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/ParkingPlaceBehavior.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/SpawnBehavior.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Body/ActiveBody.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/GarrisonContain.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/HelixContain.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/OverlordContain.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/ChinookAIUpdate.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/SupplyTruckAIUpdate.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/DynamicShroudClearingRangeUpdate.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/EMPUpdate.cpp
A merge C(1) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/PhysicsUpdate.cpp
A merge C(10) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Object.cpp
A merge C(13) GeneralsMD/Code/GameEngine/Source/Common/System/SaveGame/GameState.cpp
A merge C(14) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/ProductionUpdate.cpp
A merge C(145) GeneralsMD/Code/GameEngine/Source/GameLogic/System/GameLogic.cpp
A merge C(18) Core/Libraries/Source/WWVegas/WWMath/wwmath.h
A merge C(2) Core/GameEngine/Include/Common/GameCommon.h
A merge C(2) Core/GameEngine/Include/Common/XferCRC.h
A merge C(2) Core/GameEngine/Source/Common/System/GameCommon.cpp
A merge C(2) Core/GameEngine/Source/Common/System/SubsystemInterface.cpp
A merge C(2) Core/Libraries/Source/WWVegas/WWMath/matrix3d.cpp
A merge C(2) Core/Libraries/Source/WWVegas/WWMath/matrix3d.h
A merge C(2) Core/Libraries/Source/WWVegas/WWMath/matrix4.cpp
A merge C(2) GeneralsMD/Code/GameEngine/Include/Common/PlayerList.h
A merge C(2) GeneralsMD/Code/GameEngine/Source/Common/RTS/PlayerList.cpp
A merge C(2) GeneralsMD/Code/GameEngine/Source/Common/System/DataChunk.cpp
A merge C(2) GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AIStates.cpp
A merge C(2) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Collide/CrateCollide/SabotageInternetCenterCrateCollide.cpp
A merge C(2) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SpecialPower/SpecialPowerModule.cpp
A merge C(2) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate.cpp
A merge C(21) GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/ScriptEngine.cpp
A merge C(24) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/PartitionManager.cpp
A merge C(25) Core/GameEngine/Source/Common/INI/INI.cpp
A merge C(27) Core/GameEngine/Source/GameLogic/System/GameLogicDispatch.cpp
A merge C(3) Core/GameEngine/Include/Common/GameDefines.h
A merge C(3) Core/GameEngine/Include/Common/RandomValue.h
A merge C(3) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SpecialPower/OCLSpecialPower.cpp
A merge C(3) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Weapon.cpp
A merge C(3) GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/ScriptActions.cpp
A merge C(4) Core/GameEngine/Source/Common/System/UnicodeString.cpp
A merge C(4) Core/GameEngine/Source/Common/System/XferCRC.cpp
A merge C(4) GeneralsMD/Code/GameEngine/Source/Common/NameKeyGenerator.cpp
A merge C(4) GeneralsMD/Code/GameEngine/Source/Common/RTS/Team.cpp
A merge C(4) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Locomotor.cpp
A merge C(4) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/DockUpdate/DockUpdate.cpp
A merge C(58) GeneralsMD/Code/GameEngine/Source/Common/GlobalData.cpp
A merge C(60) GeneralsMD/Code/GameEngine/Source/Common/Recorder.cpp
A merge C(7) GeneralsMD/Code/GameEngine/Include/Common/GlobalData.h
A merge C(7) GeneralsMD/Code/GameEngine/Include/GameLogic/GameLogic.h
A merge C(7) GeneralsMD/Code/GameEngine/Source/Common/RTS/Player.cpp
A merge C(7) GeneralsMD/Code/GameEngine/Source/Common/System/FunctionLexicon.cpp
A merge C(7) GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AI.cpp
A merge C(7) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/SlowDeathBehavior.cpp
A merge C(9) Core/GameEngine/Source/Common/RandomValue.cpp
A merge C(9) GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/OpenContain.cpp
A ours_missing Core/GameEngine/Source/Common/INI/INIMultiplayer.cpp
A ours_missing Core/GameEngine/Source/Common/INI/INIParticleSys.cpp
A ours_only Core/Libraries/Include/AdaptiveQualityLevels.h
A ours_only Core/Libraries/Include/D3D8Stub.h
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIAiData.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIAnimation.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INICommandButton.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INICommandSet.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INICrate.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIDamageFX.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIGameData.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIMapData.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIModel.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIMultiplayer.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIObject.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INISpecialPower.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INITerrain.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INITerrainBridge.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INITerrainRoad.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIUpgrade.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIWater.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIWeapon.cpp
A ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIWebpageURL.cpp
A ours_only C(1) Core/GameEngine/Include/Common/GXAndroidPackage.h
A ours_only C(1) Core/GameEngine/Include/Common/GXLifecycle.h
A ours_only C(1) Core/GameEngine/Include/Common/MemoryDiagnostics.h
A ours_only C(1) Core/GameEngine/Include/Common/UpdateChecker.h
A ours_only C(1) GeneralsMD/Code/GameEngine/Source/Common/INI/INIParticleSys.cpp
A ours_only C(10) GeneralsMD/Code/GameEngine/Source/Common/GXIniManifest.cpp
A ours_only C(12) GeneralsMD/Code/GameEngine/Source/Common/GXReplayCheck.cpp
A ours_only C(16) GeneralsMD/Code/GameEngine/Include/Common/GXLowEnd.h
A ours_only C(2) Core/GameEngine/Include/Common/GXCommunityIni.h
A ours_only C(2) Core/GameEngine/Include/Common/GXCrcStream.h
A ours_only C(2) GeneralsMD/Code/GameEngine/Include/Common/File.h
A ours_only C(2) GeneralsMD/Code/GameEngine/Include/Common/GXIniManifest.h
A ours_only C(2) GeneralsMD/Code/GameEngine/Include/Common/GXOfflineMoney.h
A ours_only C(29) GeneralsMD/Code/GameEngine/Source/Common/GXPerfGuard.cpp
A ours_only C(3) Core/GameEngine/Include/Common/GXDeviceStats.h
A ours_only C(3) Core/GameEngine/Include/Common/GXManagedMods.h
A ours_only C(3) Core/GameEngine/Include/Common/GXSafeArea.h
A ours_only C(3) Core/GameEngine/Source/Common/GXSafeArea.cpp
A ours_only C(3) GeneralsMD/Code/GameEngine/Include/Common/GXSignedSettings.h
A ours_only C(4) Core/GameEngine/Include/Common/GXRenderLimit.h
A ours_only C(4) GeneralsMD/Code/GameEngine/Include/Common/GXReplayCheck.h
A ours_only C(42) Core/Libraries/Include/GXTrace.h
A ours_only C(48) Core/GameEngine/Source/Common/System/GXCrcStream.cpp
A ours_only C(5) Core/GameEngine/Include/Common/GXControlScheme.h
A ours_only C(5) Core/GameEngine/Include/Common/GXRemoteConfig.h
A ours_only C(5) Core/GameEngine/Source/Common/UpdateChecker.cpp
A ours_only C(5) GeneralsMD/Code/GameEngine/Include/Common/GXPerfGuard.h
A ours_only C(6) Core/GameEngine/Include/Common/GXNetV2.h
A ours_only C(7) GeneralsMD/Code/GameEngine/Include/Common/GXLogicPerf.h
A ours_only C(8) Core/GameEngine/Include/Common/GXAdaptiveCap.h
A ours_only C(8) Core/GameEngine/Include/Common/GXCpuHint.h
A ours_only C(8) GeneralsMD/Code/GameEngine/Source/Common/GXSignedSettings.cpp
A ours_only C(9) Core/GameEngine/Include/Common/GXLogging.h
A ours_only C(9) Core/GameEngine/Include/Common/GXMouseMode.h
A take_theirs Core/GameEngine/Include/Common/AudioAffect.h
A take_theirs Core/GameEngine/Include/Common/AudioEventInfo.h
A take_theirs Core/GameEngine/Include/Common/AudioRandomValue.h
A take_theirs Core/GameEngine/Include/Common/Debug.h
A take_theirs Core/GameEngine/Include/Common/GameType.h
A take_theirs Core/GameEngine/Include/Common/GameUtility.h
A take_theirs Core/GameEngine/Include/Common/MapObject.h
A take_theirs Core/GameEngine/Include/Common/Snapshot.h
A take_theirs Core/GameEngine/Include/Common/crc.h
A take_theirs Core/GameEngine/Include/GameLogic/LogicRandomValue.h
A take_theirs Core/GameEngine/Source/Common/AddonCompat.cpp
A take_theirs Core/GameEngine/Source/Common/CRCDebug.cpp
A take_theirs Core/GameEngine/Source/Common/GameUtility.cpp
A take_theirs Core/GameEngine/Source/Common/INI/INIAudioEventInfo.cpp
A take_theirs Core/Libraries/Include/Lib/BaseTypeCore.h
A take_theirs Core/Libraries/Include/rts/debug.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/aabox.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/cardinalspline.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/catmullromspline.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/colmath.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/colmathinlines.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/colmathline.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/euler.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/frustum.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/frustum.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/hermitespline.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/lineseg.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/matrix3.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/normalcone.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/obbox.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/ode.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/pot.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/pot.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/quat.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/rect.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/tcbspline.h
A take_theirs Core/Libraries/Source/WWVegas/WWMath/tri.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/v3_rnd.cpp
A take_theirs Core/Libraries/Source/WWVegas/WWMath/vp.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/BezFwdIterator.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/BorderColors.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/DamageFX.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/Dict.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/DiscreteCircle.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/Handicap.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/List.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/MissionStats.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/Money.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/OSDisplay.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/SpecialPower.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/TerrainTypes.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/Thing.h
A take_theirs GeneralsMD/Code/GameEngine/Include/Common/ThingFactory.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/GhostObject.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/LocomotorSet.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/AIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/ActiveBody.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/AnimationSteeringUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/AssaultTransportAIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/AutoDepositUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/AutoHealBehavior.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/BodyModule.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/BoneFXUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/CaveContain.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/CheckpointUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/ContainModule.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/ConvertToCarBombCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/CountermeasuresBehavior.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/CreateCrateDie.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/CrushDie.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/DamageModule.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/DefaultProductionExitUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/DeletionUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/DeliverPayloadAIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/DeployStyleAIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/DockUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/DozerAIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/EMPUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/EnemyNearUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/FXListDie.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/FireWeaponCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/FireWeaponWhenDamagedBehavior.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/FireWeaponWhenDeadBehavior.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/GarrisonContain.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/GrantStealthBehavior.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/HackInternetAIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/HijackerUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/HiveStructureBody.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/LifetimeUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/MissileLauncherBuildingUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/MobMemberSlavedUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/MoneyCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/NeutronBlastBehavior.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/OpenContain.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/OverlordContain.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/ParkingPlaceBehavior.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/PowerPlantUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/ProductionUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/QueueProductionExitUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/RadiusDecalUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/RailroadGuideAIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SabotageCommandCenterCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SabotageFakeBuildingCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SabotageInternetCenterCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SabotageMilitaryFactoryCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SabotagePowerPlantCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SabotageSuperweaponCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SabotageSupplyCenterCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SabotageSupplyDropzoneCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SalvageCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SlavedUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SmartBombTargetHomingUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SpawnBehavior.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SpawnPointProductionExitUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SpecialAbilityUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SpecialPowerCompletionDie.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SpecialPowerModule.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SpyVisionUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/StealthUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/StickyBombUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/StructureBody.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SupplyCenterProductionExitUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/SupplyTruckAIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/TransitionDamageFX.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/TunnelContain.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/UnitCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/UpgradeDie.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/UpgradeModule.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/VeterancyCrateCollide.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/WorkerAIUpdate.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/ObjectIter.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/PartitionManager.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/PolygonTrigger.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/TerrainLogic.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/VictoryConditions.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Weapon.h
A take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/WeaponSet.h
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/DamageFX.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/Dict.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/DiscreteCircle.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/RTS/ActionManager.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/RTS/Handicap.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/RTS/PlayerTemplate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/StatsCollector.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/System/Geometry.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/System/KindOf.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/System/List.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/TerrainTypes.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/Common/Thing/Thing.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AIDock.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AIGuard.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/AI/AIGuardRetaliate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Map/PolygonTrigger.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Armor.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/BridgeBehavior.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/GenerateMinefieldBehavior.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/GrantStealthBehavior.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/JetSlowDeathBehavior.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/POWTruckBehavior.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/PrisonBehavior.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Behavior/PropagandaCenterBehavior.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Body/UndeadBody.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Collide/CrateCollide/SabotagePowerPlantCrateCollide.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Collide/CrateCollide/SalvageCrateCollide.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/CaveContain.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/ParachuteContain.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Die/DamDie.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Die/RebuildHoleExposeDie.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/FiringTracker.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SimpleObjectIterator.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SpecialPower/BaikonurLaunchPower.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SpecialPower/CashHackSpecialPower.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SpecialPower/DefectorSpecialPower.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SpecialPower/DemoralizeSpecialPower.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/SpecialPower/SpyVisionSpecialPower.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/AssaultTransportAIUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/HackInternetAIUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/JetAIUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/MissileAIUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/POWTruckAIUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/TransportAIUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AIUpdate/WanderAIUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AssistedTargetingUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/AutoDepositUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/BoneFXUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/CheckpointUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/CleanupHazardUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/CommandButtonHuntUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/DeletionUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/DockUpdate/SupplyWarehouseDockUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/EnemyNearUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/FireSpreadUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/FloatUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/HordeUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/LifetimeUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/MobMemberSlavedUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/NeutronMissileSlowDeathUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/OCLUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/PointDefenseLaserUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/ProductionExitUpdate/DefaultProductionExitUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/ProductionExitUpdate/QueueProductionExitUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/ProductionExitUpdate/SupplyCenterProductionExitUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/ProneUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/SmartBombTargetHomingUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/SpectreGunshipDeploymentUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/SpectreGunshipUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/StickyBombUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/StructureCollapseUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/StructureToppleUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/TensileFormationUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/ToppleUpdate.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Update/UpdateModule.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Upgrade/UnpauseSpecialPowerUpgrade.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/Scripts.cpp
A take_theirs GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/VictoryConditions.cpp
B both_new Core/GameEngine/Include/Common/GOUIColors.h
B both_new Core/GameEngine/Include/Common/GameMemory.h
B both_new Core/GameEngine/Source/Common/GOUIColors.cpp
B both_new Core/GameEngine/Source/Common/LocalApiLive.cpp
B both_new Core/GameEngine/Source/Common/LocalApiReaders.cpp
B both_new Core/GameEngine/Source/Common/System/GameMemoryInitPools_Generals.inl
B both_new Core/GameEngine/Source/Common/System/GameMemoryInitPools_GeneralsMD.inl
B both_new C(23) Core/GameEngine/Source/Common/System/GameMemory.cpp
B both_new C(5) Core/GameEngine/Source/Common/System/GameMemoryNull.cpp
B go_deleted Core/GameEngine/Include/Common/MiniDumper.h
B go_deleted GeneralsMD/Code/GameEngine/Include/Common/CommandLine.h
B go_deleted GeneralsMD/Code/GameEngine/Include/Common/PerfTimer.h
B go_deleted GeneralsMD/Code/GameEngine/Source/Common/PerfTimer.cpp
B go_deleted C(1) GeneralsMD/Code/GameEngine/Include/Common/StatsExporter.h
B go_deleted C(14) GeneralsMD/Code/GameEngine/Source/Common/CommandLine.cpp
B go_deleted C(2) GeneralsMD/Code/GameEngine/Source/Common/version.cpp
B go_deleted C(4) GeneralsMD/Code/GameEngine/Source/Common/StatsExporter.cpp
B go_new Core/GameEngine/Include/Common/BIGFileSystem.h
B go_new Core/GameEngine/Include/Common/CommandLine.h
B go_new Core/GameEngine/Include/Common/GameMemoryNull.inl
B go_new Core/GameEngine/Include/Common/Language.h
B go_new Core/GameEngine/Include/Common/MapReaderWriterInfo.h
B go_new Core/GameEngine/Include/Common/MiniLog.h
B go_new Core/GameEngine/Include/Common/PerfTimer.h
B go_new Core/GameEngine/Include/Common/version.h
B go_new Core/GameEngine/Source/Common/CommandLine.cpp
B go_new Core/GameEngine/Source/Common/Language.cpp
B go_new Core/GameEngine/Source/Common/MiniLog.cpp
B go_new Core/GameEngine/Source/Common/PerfTimer.cpp
B go_new Core/GameEngine/Source/Common/System/BIGFileSystem.cpp
B go_new Core/GameEngine/Source/Common/version.cpp
B go_new Core/Libraries/Source/Lib/Include/Lib/Profile.h
B keep_ours Core/GameEngine/Source/Common/Audio/AudioRequest.cpp
B keep_ours Core/GameEngine/Source/Common/INI/INIDrawGroupInfo.cpp
B keep_ours Core/GameEngine/Source/Common/INI/INIMappedImage.cpp
B keep_ours C(1) Core/GameEngine/Include/Common/LocalFileSystem.h
B keep_ours C(1) Core/GameEngine/Source/Common/System/StreamingArchiveFile.cpp
B merge Core/GameEngine/Include/Common/FramePacer.h
B merge Core/GameEngine/Include/Common/FrameRateLimit.h
B merge Core/GameEngine/Include/Common/GameAudio.h
B merge Core/GameEngine/Include/Common/STLTypedefs.h
B merge Core/GameEngine/Source/Common/Audio/GameMusic.cpp
B merge Core/GameEngine/Source/Common/Audio/GameSounds.cpp
B merge Core/GameEngine/Source/Common/System/ArchiveFile.cpp
B merge GeneralsMD/Code/GameEngine/Include/Common/CriticalSection.h
B merge GeneralsMD/Code/GameEngine/Source/Common/GameMain.cpp
B merge GeneralsMD/Code/GameEngine/Source/Common/System/StackDump.cpp
B merge C(1) Core/GameEngine/Include/Common/AcademyStats.h
B merge C(1) Core/GameEngine/Include/Common/ArchiveFile.h
B merge C(1) Core/GameEngine/Include/Common/Radar.h
B merge C(1) Core/GameEngine/Include/Common/file.h
B merge C(1) Core/GameEngine/Source/Common/Audio/GameAudio.cpp
B merge C(1) Core/GameEngine/Source/Common/Audio/simpleplayer.cpp
B merge C(1) Core/GameEngine/Source/Common/Diagnostic/SimulationMathCrc.cpp
B merge C(1) Core/GameEngine/Source/Common/System/Radar.cpp
B merge C(1) GeneralsMD/Code/GameEngine/Include/Common/CustomMatchPreferences.h
B merge C(107) GeneralsMD/Code/GameEngine/Source/Common/GameEngine.cpp
B merge C(12) Core/GameEngine/Source/Common/System/Debug.cpp
B merge C(14) Core/GameEngine/Source/Common/FramePacer.cpp
B merge C(16) GeneralsMD/Code/GameEngine/Source/Common/GameLOD.cpp
B merge C(2) Core/GameEngine/Include/Common/FileSystem.h
B merge C(2) Core/GameEngine/Source/Common/FrameRateLimit.cpp
B merge C(2) Core/GameEngine/Source/Common/System/FileSystem.cpp
B merge C(2) Core/GameEngine/Source/Common/WorkerProcess.cpp
B merge C(3) GeneralsMD/Code/GameEngine/Include/Common/GameLOD.h
B merge C(4) Core/GameEngine/Include/Common/ArchiveFileSystem.h
B merge C(4) Core/GameEngine/Include/Common/OptionPreferences.h
B merge C(4) Core/GameEngine/Source/Common/ReplaySimulation.cpp
B merge C(4) Core/GameEngine/Source/Common/System/LocalFile.cpp
B merge C(4) GeneralsMD/Code/GameEngine/Include/Common/GameEngine.h
B merge C(4) GeneralsMD/Code/GameEngine/Source/Common/System/QuotedPrintable.cpp
B merge C(45) Core/GameEngine/Source/Common/System/ArchiveFileSystem.cpp
B merge C(5) Core/GameEngine/Source/Common/UserPreferences.cpp
B merge C(6) Core/GameEngine/Source/Common/OptionPreferences.cpp
B merge C(8) GeneralsMD/Code/GameEngine/Source/Common/System/registry.cpp
B ours_missing Core/GameEngine/Source/Common/INI/INIControlBarScheme.cpp
B ours_missing Core/GameEngine/Source/Common/INI/INIMapCache.cpp
B ours_only Core/GameEngine/Include/Common/GameMemoryNull.h
B ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIControlBarScheme.cpp
B ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIDrawGroupInfo.cpp
B ours_only GeneralsMD/Code/GameEngine/Source/Common/INI/INIMappedImage.cpp
B ours_only C(1) GeneralsMD/Code/GameEngine/Source/Common/INI/INIMapCache.cpp
B take_theirs Core/GameEngine/Source/Common/Audio/AudioEventRTS.cpp
B take_theirs Core/GameEngine/Source/Common/System/GameMemoryInit.cpp
B take_theirs Core/GameEngine/Source/Common/System/MiniDumper.cpp
B take_theirs Core/Libraries/Include/rts/profile.h
B take_theirs GeneralsMD/Code/GameEngine/Include/Common/Language.h
B take_theirs GeneralsMD/Code/GameEngine/Include/Common/MapReaderWriterInfo.h
B take_theirs GeneralsMD/Code/GameEngine/Include/Common/MiniLog.h
B take_theirs GeneralsMD/Code/GameEngine/Include/Common/version.h
B take_theirs GeneralsMD/Code/GameEngine/Include/GameLogic/Module/RadarUpdate.h
B take_theirs GeneralsMD/Code/GameEngine/Source/Common/Language.cpp
B take_theirs GeneralsMD/Code/GameEngine/Source/Common/MiniLog.cpp
B take_theirs GeneralsMD/Code/GameEngine/Source/Common/System/CriticalSection.cpp

## Kept-ours files: what of GO 12.3 is in, what is left, and why (12/12/2026)

Method: both sides reduced to the code the compiler actually sees with this build's macro set (clang -dM of the
Zero Hour GENONLINE build: RETAIL_COMPATIBLE_CRC 0, XFER_SAVE 0, AIGROUP 0, NETWORKING 0, PRESERVE_* as GO),
by simport/unifdef.py, then a normalized diff (simport/ndiff.py). Diffs: simport/gl_act.diff, simport/act_*.diff.

GameLogic.cpp (169 active hunks, nearly all ours-only GX traces/CRC-revision/load-map fallback):
- Already identical to GO in the active code: per-frame update order and the module/sleepy-update loop
  (incl. the exclusive disabled-types mask), random colour/position/faction from the logical seed, the
  8-slot retail colour rule, object ID reset, opening start-position search, CRC generation.
- Left, cannot change state: object lookup table (GO hash map vs ours vector; lookup only, iteration is m_objList),
  load-screen fade/camera limits/zoom (client), opening-unit-order submission at the load screen (GO sends them as
  ordinary network orders, which reach the sim as commands and are in the replay), CRC-mismatch dialog text/traces,
  MSG_LOGIC_CRC_PLAYBACK (local message type), slot lookup by "player%d" name key vs GO's slot table (same player).
- Ported in phase 3b because they touch startNewGame: GO's bad-lobby team guard, WWMath::Sqrt for start-spot
  distances (sqrt of a float in double then rounded is the same float, but taken as GO has it), and the local-player
  test by slot number instead of by name.
GameLogicDispatch.cpp (26 hunks): left are the playback CRC message, game-speed/pacing (local), the CRC sender's
slot lookup (same slot) and the replay camera user-action count (client). isInRegionNoZ == containsWithin.
Recorder.cpp (61 hunks): left are file paths, header strings, queued-replay dialogs, CRC queue bookkeeping and the
playback CRC message. Ported in 3b: GO sets the recorded local slot (including -1) on the replay's GameInfo; ours
derived it from the slot IP, which can pick another slot, and the local slot feeds startNewGame.
GameState*.cpp, GlobalData.cpp: save/load and user-data paths, display settings, network cushion length; no INI
field that the simulation reads differs (only UserDataLeafName). Saves are not used by replays or network games.
