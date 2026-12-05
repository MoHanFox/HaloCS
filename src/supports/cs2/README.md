对应参数
```text
include/
├── manifest.json             # build number, modules, stage status, signature counts
├── cs2.hpp                   # single-include amalgamation
├── macros.hpp                # SCHEMA_FIELD helpers
├── buttons.{hpp,json}        # kbutton table
├── schemas/
│   ├── <module>_dll.hpp      # per-module schema classes (size + field metadata)
│   └── schemas.json          # structured classes/enums for tooling
├── patterns/
│   ├── patterns.json         # every signature: pattern, rva, prototype, prologue bytes
│   └── patterns.hpp
├── offsets/
│   ├── offsets.{hpp,json}    # dwXxx globals (a2x-compatible) + RIP-relative sig globals
│   └── offsets_all.json      # every resolved global, tagged global / signature / interface
├── interfaces/
│   ├── interfaces.hpp        # typed ifc::<module>::<Class> wrappers
│   └── vtables.json          # primary vtable of every registered interface
├── protobufs/protobufs.{hpp,json}
├── engine/                   # hand-verified non-schema structs + drop-in .h each:
│   └── engine_structs.json   #   CCSGOInput, CUserCmd, CCSGOUserCmdPB, CBaseUserCmdPB,
│                             #   CSubtickMoveStep, CInButtonStatePB, CCSGOInputHistoryEntryPB,
│                             #   CSGOInterpolationInfoPB, CMsgQAngle, CMsgVector, CViewSetup,
│                             #   CSwapChainDx11
├── impl/entity_system.hpp    # CGameEntitySystem helpers + CHandle<T>::Get() resolvers
├── convars/convars.{json,hpp}      # every ConVar / ConCommand with type, value, flags
├── gameevents/gameevents.json      # every registered game event + typed keys
├── weapons/weapons.json            # CCSWeaponBaseVData of weapons present at dump time
├── entities/entities.json          # live entity snapshot at dump time
└── verified_features.json
```