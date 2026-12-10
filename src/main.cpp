#include "core/GeoDanEngine.hpp"
#include <Geode/Geode.hpp>

using namespace geode::prelude;

$on_mod(Loaded) {
    auto cachePath = Mod::get()->getSaveDir() / "geodan_cache.tsv";
    geodan::GeoDanEngine::get().setPersistencePath(cachePath);
}
