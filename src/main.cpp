#include "core/GeoDanEngine.hpp"
#include <Geode/Geode.hpp>

using namespace geode::prelude;

$on_mod(Loaded) {
    geodan::GeoDanEngine::get().setPersistencePath(
        Mod::get()->getSaveDir() / "geodan_cache.tsv"
    );
}
