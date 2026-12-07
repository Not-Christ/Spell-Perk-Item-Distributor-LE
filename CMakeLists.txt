add_library(po3_SpellPerkItemDistributor SHARED
    exports.def
    src/PCH.cpp
    src/main.cpp
    src/Cache.cpp
    src/DeathDistribution.cpp
    src/Distribute.cpp
    src/DistributeManager.cpp
    src/DistributePCLevelMult.cpp
    src/ExclusiveGroups.cpp
    src/FormData.cpp
    src/KeywordDependencies.cpp
    src/LinkedDistribution.cpp
    src/LogBuffer.cpp
    src/LookupConfigs.cpp
    src/LookupFilters.cpp
    src/LookupForms.cpp
    src/LookupNPC.cpp
    src/PCLevelMultManager.cpp
    src/Outfits/OutfitManager.cpp
    src/Outfits/OutfitManager+Death.cpp
    src/Outfits/OutfitManager+Equip.cpp
    src/Outfits/OutfitManager+Hooks.cpp
    src/Outfits/OutfitManager+Papyrus.cpp
    src/Outfits/OutfitManager+Resolution.cpp
    src/Outfits/OutfitsManager+SaveLoad.cpp
)

target_include_directories(po3_SpellPerkItemDistributor PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../common/RE_LE_Compat"
    "${SIMPLEINI_INCLUDE_DIR}"
)

target_link_libraries(po3_SpellPerkItemDistributor PRIVATE
    unordered_dense::unordered_dense
    spdlog::spdlog
    Shell32
    Ole32
)

target_compile_features(po3_SpellPerkItemDistributor PRIVATE cxx_std_23)
target_compile_definitions(po3_SpellPerkItemDistributor PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_precompile_headers(po3_SpellPerkItemDistributor PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/PCH.h")
target_link_options(po3_SpellPerkItemDistributor PRIVATE "/DEF:${CMAKE_CURRENT_SOURCE_DIR}/exports.def")

set_target_properties(po3_SpellPerkItemDistributor PROPERTIES
    VcpkgApplocalDeps false
    VS_GLOBAL_VcpkgApplocalDeps false
    OUTPUT_NAME "po3_SpellPerkItemDistributor"
    PREFIX ""
)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/po3_SpellPerkItemDistributor.ini"
    "${CMAKE_CURRENT_BINARY_DIR}/po3_SpellPerkItemDistributor.ini"
    COPYONLY
)
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
    "${CMAKE_CURRENT_BINARY_DIR}/LICENSE"
    COPYONLY
)
