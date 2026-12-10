#pragma once

#include <Geode/Geode.hpp>
#include <algorithm>

namespace geodan::ui {

inline CCMenuItemSpriteExtra* createDanTriangleButton(
    cocos2d::CCObject* target,
    cocos2d::SEL_MenuHandler selector
) {
    using namespace geode::prelude;

    auto sprite = CCSprite::create("dan_icon.png"_spr);
    if (!sprite) {
        sprite = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
    }

    if (sprite) {
        const float maxDim = std::max(1.f, std::max(sprite->getContentWidth(), sprite->getContentHeight()));
        sprite->setScale(34.f / maxDim);
        sprite->setColor({255, 85, 75});
    }

    return CCMenuItemSpriteExtra::create(sprite, target, selector);
}

} // namespace geodan::ui
