#include "GeoDanPopup.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fmt/format.h>
#include <vector>

using namespace geode::prelude;

namespace geodan::ui {

namespace {

// Dedicated Gamemode Breakdown Popup triggered by the Cube icon button
class GamemodeBreakdownPopup : public geode::Popup {
protected:
    bool init(const gdodcd::GDodcdProfile& profile, bool hasValid) {
        if (!Popup::init(360.f, 245.f)) {
            return false;
        }
        this->setTitle("Gamemode Breakdown");

        auto winSize = m_mainLayer->getContentSize();

        constexpr std::array<gdodcd::SkillsetId, 9> kGamemodes = {
            gdodcd::SkillsetId::Cube,
            gdodcd::SkillsetId::Ship,
            gdodcd::SkillsetId::Ball,
            gdodcd::SkillsetId::UFO,
            gdodcd::SkillsetId::Wave,
            gdodcd::SkillsetId::Robot,
            gdodcd::SkillsetId::Spider,
            gdodcd::SkillsetId::OldSwing,
            gdodcd::SkillsetId::NewSwing
        };

        double totalModeSec = 0.0;
        double maxModeScore = 1.0;
        if (hasValid) {
            for (auto gm : kGamemodes) {
                const auto& bar = profile.skillsetScores[static_cast<size_t>(gm)];
                totalModeSec += bar.activeTimeSec;
                maxModeScore = std::max(maxModeScore, bar.score);
            }
        }

        const float startY = winSize.height - 46.f;
        const float rowStep = 20.5f;

        for (size_t i = 0; i < kGamemodes.size(); ++i) {
            const auto gmId = kGamemodes[i];
            const auto& bar = profile.skillsetScores[static_cast<size_t>(gmId)];
            const bool active = hasValid && (bar.score > 0.1 || bar.activeTimeSec > 0.05);

            const float rowY = startY - static_cast<float>(i) * rowStep;

            // Gamemode Name
            auto nameLbl = CCLabelBMFont::create(
                std::string(gdodcd::skillsetName(gmId)).c_str(),
                "chatFont.fnt"
            );
            nameLbl->setAnchorPoint({0.f, 0.5f});
            nameLbl->setScale(0.72f);
            nameLbl->setPosition({22.f, rowY});
            nameLbl->setColor(active ? ccColor3B{255, 255, 255} : ccColor3B{120, 125, 138});
            m_mainLayer->addChild(nameLbl);

            // Rating Score
            std::string scoreStr = active ? fmt::format("{:.2f}", bar.score) : "--";
            auto scoreLbl = CCLabelBMFont::create(scoreStr.c_str(), "goldFont.fnt");
            scoreLbl->setAnchorPoint({1.f, 0.5f});
            scoreLbl->setScale(0.42f);
            scoreLbl->setPosition({146.f, rowY});
            if (!active) scoreLbl->setOpacity(130);
            m_mainLayer->addChild(scoreLbl);

            // Playtime %
            const double pct = (active && totalModeSec > 0.01)
                ? (100.0 * bar.activeTimeSec / totalModeSec)
                : 0.0;
            std::string pctStr = active ? fmt::format("{:.0f}%", pct) : "0%";
            auto pctLbl = CCLabelBMFont::create(pctStr.c_str(), "chatFont.fnt");
            pctLbl->setAnchorPoint({1.f, 0.5f});
            pctLbl->setScale(0.64f);
            pctLbl->setColor({165, 215, 255});
            pctLbl->setPosition({184.f, rowY});
            if (!active) pctLbl->setOpacity(120);
            m_mainLayer->addChild(pctLbl);

            // Demand Bar
            const float barX = 194.f;
            const float barW = 142.f;
            const float barH = 9.f;
            auto track = CCLayerColor::create({18, 22, 34, 210}, barW, barH);
            track->setPosition({barX, rowY - barH * 0.5f});
            m_mainLayer->addChild(track);

            if (active && bar.score > 0.05) {
                const float fillRatio = std::clamp(static_cast<float>(bar.score / maxModeScore), 0.06f, 1.0f);
                auto fill = CCLayerColor::create({95, 205, 255, 235}, barW * fillRatio, barH);
                fill->setPosition({barX, rowY - barH * 0.5f});
                m_mainLayer->addChild(fill);
            }
        }

        return true;
    }

public:
    static GamemodeBreakdownPopup* create(const gdodcd::GDodcdProfile& profile, bool hasValid) {
        auto ret = new GamemodeBreakdownPopup();
        if (ret && ret->init(profile, hasValid)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// Fixed colour per skillset/gamemode index, so each label matches its line.
ccColor4F seriesColorFor(size_t idx) {
    const float hue = std::fmod(static_cast<float>(idx) * 137.508f, 360.f);
    const float c = 0.72f;
    const float hp = hue / 60.f;
    const float x = c * (1.f - std::fabs(std::fmod(hp, 2.f) - 1.f));
    float r = 0.f, g = 0.f, b = 0.f;
    if (hp < 1.f)      { r = c; g = x; }
    else if (hp < 2.f) { r = x; g = c; }
    else if (hp < 3.f) { g = c; b = x; }
    else if (hp < 4.f) { g = x; b = c; }
    else if (hp < 5.f) { r = x; b = c; }
    else               { r = c; b = x; }
    const float m = 1.f - c;
    return ccc4f(r + m, g + m, b + m, 1.f);
}

ccColor3B toColor3B(const ccColor4F& c) {
    return ccc3(static_cast<GLubyte>(c.r * 255.f), static_cast<GLubyte>(c.g * 255.f), static_cast<GLubyte>(c.b * 255.f));
}

// Red X over an icon when its toggle is off.
void addDisabledX(CCNode* container, bool on) {
    if (on) return;
    auto x = CCDrawNode::create();
    const ccColor4F red = ccc4f(1.f, 0.2f, 0.2f, 1.f);
    x->drawSegment({4.f, 4.f}, {22.f, 22.f}, 2.2f, red);
    x->drawSegment({22.f, 4.f}, {4.f, 22.f}, 2.2f, red);
    container->addChild(x, 10);
}

// Cup icon for the "Show skillsets" toggle. Red X when off.
CCNode* createTrophyBadge(bool on) {
    auto container = CCNode::create();
    container->setContentSize({26.f, 26.f});
    auto draw = CCDrawNode::create();
    const ccColor4F gold = on ? ccc4f(1.f, 0.82f, 0.25f, 1.f) : ccc4f(0.45f, 0.45f, 0.5f, 1.f);
    const ccColor4F none = ccc4f(0.f, 0.f, 0.f, 0.f);
    CCPoint cup[4] = {{5.f, 20.f}, {21.f, 20.f}, {18.f, 11.f}, {8.f, 11.f}};
    draw->drawPolygon(cup, 4, gold, 0.f, none);
    CCPoint stem[4] = {{11.f, 11.f}, {15.f, 11.f}, {14.f, 6.f}, {12.f, 6.f}};
    draw->drawPolygon(stem, 4, gold, 0.f, none);
    CCPoint base[4] = {{8.f, 6.f}, {18.f, 6.f}, {18.f, 3.f}, {8.f, 3.f}};
    draw->drawPolygon(base, 4, gold, 0.f, none);
    container->addChild(draw);
    addDisabledX(container, on);
    return container;
}

// Icon for the graph style toggle: bars when barMode, zig-zag line otherwise.
CCNode* createGraphStyleBadge(bool barMode) {
    auto container = CCNode::create();
    container->setContentSize({26.f, 26.f});
    auto draw = CCDrawNode::create();
    const ccColor4F col = ccc4f(0.45f, 0.85f, 1.f, 1.f);
    if (barMode) {
        for (int i = 0; i < 4; ++i) {
            const float x = 5.f + static_cast<float>(i) * 5.f;
            const float h = (i % 2 == 0) ? 18.f : 11.f;
            CCPoint bar[4] = {{x, 4.f}, {x + 3.f, 4.f}, {x + 3.f, 4.f + h}, {x, 4.f + h}};
            draw->drawPolygon(bar, 4, col, 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
        }
    } else {
        const CCPoint pts[5] = {{4.f, 8.f}, {10.f, 18.f}, {15.f, 6.f}, {20.f, 16.f}, {23.f, 12.f}};
        for (int i = 0; i < 4; ++i) {
            draw->drawSegment(pts[i], pts[i + 1], 1.6f, col);
        }
    }
    container->addChild(draw);
    return container;
}

// Creates a crisp circular Cube icon sprite matching the user's hand-drawn cube button sketch
CCNode* createCubeButtonBadge() {
    auto container = CCNode::create();
    container->setContentSize({26.f, 26.f});

    if (auto customCube = CCSprite::create("cube_icon.png"_spr)) {
        if (customCube->getTexture() && customCube->getContentWidth() > 4.f) {
            const float maxDim = std::max(1.f, std::max(customCube->getContentWidth(), customCube->getContentHeight()));
            customCube->setScale(24.f / maxDim);
            customCube->setPosition({13.f, 13.f});
            container->addChild(customCube);
            return container;
        }
    }

    auto draw = CCDrawNode::create();
    const CCPoint center{13.f, 13.f};

    // Outer circle
    draw->drawDot(center, 12.5f, ccc4f(0.10f, 0.13f, 0.22f, 0.95f));
    constexpr int kSegs = 28;
    for (int i = 0; i < kSegs; ++i) {
        const float a1 = (static_cast<float>(i) / kSegs) * 6.283185f;
        const float a2 = (static_cast<float>(i + 1) / kSegs) * 6.283185f;
        draw->drawSegment(
            {center.x + std::cos(a1) * 12.f, center.y + std::sin(a1) * 12.f},
            {center.x + std::cos(a2) * 12.f, center.y + std::sin(a2) * 12.f},
            1.1f,
            ccc4f(0.45f, 0.82f, 1.0f, 0.95f)
        );
    }

    // Tilted GD Cube icon inside circle
    auto cubeNode = CCNode::create();
    cubeNode->setPosition(center);
    cubeNode->setRotation(-12.f);

    auto cubeDraw = CCDrawNode::create();
    CCPoint body[4] = {{-6.f, -6.f}, {6.f, -6.f}, {6.f, 6.f}, {-6.f, 6.f}};
    cubeDraw->drawPolygon(body, 4, ccc4f(0.32f, 0.78f, 1.0f, 0.95f), 0.9f, ccc4f(1.f, 1.f, 1.f, 1.f));

    // Two eyes + mouth
    CCPoint eyeL[4] = {{-3.8f, 1.0f}, {-1.2f, 1.0f}, {-1.2f, 3.6f}, {-3.8f, 3.6f}};
    CCPoint eyeR[4] = {{1.2f, 1.0f}, {3.8f, 1.0f}, {3.8f, 3.6f}, {1.2f, 3.6f}};
    CCPoint mouth[4] = {{-3.8f, -3.6f}, {3.8f, -3.6f}, {3.8f, -1.4f}, {-3.8f, -1.4f}};
    cubeDraw->drawPolygon(eyeL, 4, ccc4f(0.08f, 0.11f, 0.18f, 1.f), 0.f, ccc4f(0, 0, 0, 0));
    cubeDraw->drawPolygon(eyeR, 4, ccc4f(0.08f, 0.11f, 0.18f, 1.f), 0.f, ccc4f(0, 0, 0, 0));
    cubeDraw->drawPolygon(mouth, 4, ccc4f(0.08f, 0.11f, 0.18f, 1.f), 0.f, ccc4f(0, 0, 0, 0));

    cubeNode->addChild(cubeDraw);
    container->addChild(draw);
    container->addChild(cubeNode);
    return container;
}

} // namespace

GeoDanPopup* GeoDanPopup::create(GJGameLevel* level) {
    auto ret = new GeoDanPopup();
    if (ret && ret->init(level)) {
        ret->autorelease();
        return ret;
    }
    CC_SAFE_DELETE(ret);
    return nullptr;
}

std::string GeoDanPopup::extractDecompressedLevelString(GJGameLevel* level) {
    if (!level) return "";
    std::string encoded = level->m_levelString;
    if (encoded.empty()) return "";

    std::string raw = ZipUtils::decompressString(encoded, false, 0);
    return raw.empty() ? encoded : raw;
}

std::string GeoDanPopup::resolveLevelAudioPath(GJGameLevel* level) {
    if (!level) return "";

    // 1. Custom Newgrounds / GD Song ID
    if (level->m_songID > 0) {
        if (auto* mdm = MusicDownloadManager::sharedState()) {
            std::string path = mdm->pathForSong(level->m_songID);
            if (!path.empty() && CCFileUtils::sharedFileUtils()->isFileExist(path)) {
                return path;
            }
        }
    }

    // 2. Official Main Level Audio Track
    std::string fileName = LevelTools::getAudioFileName(level->m_audioTrack);
    if (!fileName.empty()) {
        std::string fullPath = CCFileUtils::sharedFileUtils()->fullPathForFilename(fileName.c_str(), false);
        if (!fullPath.empty() && CCFileUtils::sharedFileUtils()->isFileExist(fullPath)) {
            return fullPath;
        }
    }

    return "";
}

bool GeoDanPopup::init(GJGameLevel* level) {
    if (!Popup::init(460.f, 285.f)) {
        return false;
    }

    m_level = level;
    auto winSize = m_mainLayer->getContentSize();

    if (m_title) {
        m_title->setVisible(false);
    }

    const float splitX = 205.f;
    auto divider = CCLayerColor::create({255, 255, 255, 65}, 1.5f, winSize.height - 24.f);
    divider->setPosition({splitX, 12.f});
    m_mainLayer->addChild(divider, 5);

    auto infoMenu = CCMenu::create();
    infoMenu->setPosition({splitX - 18.f, winSize.height - 20.f});
    auto infoSprite = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
    infoSprite->setScale(0.65f);
    auto infoBtn = CCMenuItemSpriteExtra::create(
        infoSprite,
        this,
        menu_selector(GeoDanPopup::onInfoClicked)
    );
    infoMenu->addChild(infoBtn);
    m_mainLayer->addChild(infoMenu, 10);

    m_leftContent = CCNode::create();
    m_leftContent->setContentSize({splitX, winSize.height});
    m_leftContent->setPosition({0.f, 0.f});
    m_mainLayer->addChild(m_leftContent, 4);

    m_rightContent = CCNode::create();
    m_rightContent->setContentSize({winSize.width - splitX, winSize.height});
    m_rightContent->setPosition({splitX, 0.f});
    m_mainLayer->addChild(m_rightContent, 4);

    std::optional<LevelAnalysisResult> cachedResult;
    if (m_level) {
        std::string raw = extractDecompressedLevelString(m_level);
        if (!raw.empty()) {
            uint64_t h = 14695981039346656037ULL;
            for (unsigned char c : raw) {
                h ^= static_cast<uint64_t>(c);
                h *= 1099511628211ULL;
            }
            cachedResult = GeoDanEngine::get().getCached(
                static_cast<int64_t>(m_level->m_levelID),
                h
            );
        }
    }

    m_currentResult = cachedResult;
    this->rebuildContent(m_currentResult);
    this->scheduleUpdate();
    return true;
}

void GeoDanPopup::update(float dt) {
    Popup::update(dt);

    // 1. Clamp horizontal skillset scroll bounds
    if (m_skillScroll && m_scrollThumb && m_skillScroll->m_contentLayer) {
        const float viewW = m_skillScroll->getContentWidth();
        const float contentW = m_skillScroll->m_contentLayer->getContentWidth();
        const float maxScroll = std::max(0.f, contentW - viewW);

        float posX = m_skillScroll->m_contentLayer->getPositionX();
        const float clampedPosX = std::clamp(posX, -maxScroll, 0.f);
        if (posX != clampedPosX) {
            m_skillScroll->m_contentLayer->setPositionX(clampedPosX);
        }

        const float progress = (maxScroll > 0.f)
            ? std::clamp(-clampedPosX / maxScroll, 0.f, 1.f)
            : 0.f;

        const float trackW = viewW;
        const float thumbW = m_scrollThumb->getContentWidth();
        const float travel = std::max(0.f, trackW - thumbW);
        m_scrollThumb->setPositionX(14.f + progress * travel);
    }

    // 2. Live Analysis Debug Preview inside Diff Graph box while analyzing
    if (m_isAnalyzing && m_level) {
        m_analyzeElapsedSec += dt;
        const auto prog = GeoDanEngine::get().getProgress(static_cast<int64_t>(m_level->m_levelID));

        if (m_timeAnalyzeLbl) {
            std::string tStr = fmt::format("TIME TO ANALYZE: {:.1f}s", m_analyzeElapsedSec);
            m_timeAnalyzeLbl->setString(tStr.c_str());
        }

        if (m_liveStatusLbl) {
            std::string sStr = prog.statusText.empty()
                ? "Analyzing 240 TPS trajectories..."
                : prog.statusText;
            m_liveStatusLbl->setString(sStr.c_str());
        }

        if (m_liveGraphNode) {
            m_liveGraphNode->clear();

            const float rightW = m_rightContent->getContentWidth();
            const float graphX = 14.f;
            const float graphY = 22.f;
            const float graphW = rightW - 56.f;
            const float graphH = 82.f;

            if (prog.liveViewport.has_value()) {
                const auto& snap = *prog.liveViewport;
                const double viewMinX = snap.leadPlayer.x - 105.0;
                const double viewMaxX = snap.leadPlayer.x + 335.0;
                const double viewW = std::max(1.0, viewMaxX - viewMinX);

                const double centerY = std::max(135.0, snap.leadPlayer.y);
                const double viewMinY = std::max(-15.0, centerY - 145.0);
                const double viewMaxY = viewMinY + 290.0;
                const double viewH = viewMaxY - viewMinY;

                // Points are clamped into the preview rectangle instead of using a clipping node:
                // nested clipping was leaving the preview blank in game.
                auto toScreen = [&](double wx, double wy) -> CCPoint {
                    const float sx = graphX + static_cast<float>((wx - viewMinX) / viewW) * graphW;
                    const float sy = graphY + 5.f + static_cast<float>((wy - viewMinY) / viewH) * (graphH - 8.f);
                    return {
                        std::clamp(sx, graphX + 1.f, graphX + graphW - 1.f),
                        std::clamp(sy, graphY + 1.f, graphY + graphH - 1.f)
                    };
                };

                auto drawBox = [&](const hitboarder::AABB& box, ccColor4F fill, ccColor4F border, float borderW = 0.8f) {
                    if (box.maxX < viewMinX || box.minX > viewMaxX || box.maxY < viewMinY || box.minY > viewMaxY) return;
                    CCPoint p0 = toScreen(box.minX, box.minY);
                    CCPoint p1 = toScreen(box.maxX, box.maxY);
                    if (p1.x - p0.x < 1.5f) p1.x = p0.x + 1.5f;
                    if (p1.y - p0.y < 1.5f) p1.y = p0.y + 1.5f;
                    CCPoint verts[4] = {
                        {p0.x, p0.y},
                        {p1.x, p0.y},
                        {p1.x, p1.y},
                        {p0.x, p1.y}
                    };
                    m_liveGraphNode->drawPolygon(verts, 4, fill, borderW, border);
                };

                // 1. Scrolling vertical grid lines every 150 GD units (5 blocks)
                const double firstGridX = std::floor(viewMinX / 150.0) * 150.0;
                for (double gx = firstGridX; gx <= viewMaxX; gx += 150.0) {
                    m_liveGraphNode->drawSegment(
                        toScreen(gx, viewMinY),
                        toScreen(gx, viewMaxY),
                        0.5f,
                        ccc4f(1.0f, 1.0f, 1.0f, 0.08f)
                    );
                }

                // 2. Floor line (y = 0)
                if (viewMinY <= 0.0 && viewMaxY >= 0.0) {
                    m_liveGraphNode->drawSegment(
                        toScreen(viewMinX, 0.0),
                        toScreen(viewMaxX, 0.0),
                        1.1f,
                        ccc4f(0.45f, 0.70f, 1.0f, 0.65f)
                    );
                }

                // 3. Portals
                for (const auto& portal : snap.visiblePortals) {
                    drawBox(
                        portal.bounds,
                        ccc4f(0.20f, 0.85f, 0.45f, 0.20f),
                        ccc4f(0.30f, 0.95f, 0.55f, 0.75f),
                        0.75f
                    );
                }

                // 4. Orbs, Pads & Coins
                for (const auto& obj : snap.visibleInteractives) {
                    const bool isCoin = (obj.kind == hitboarder::InteractiveKind::SecretOrUserCoin);
                    drawBox(
                        obj.bounds,
                        isCoin ? ccc4f(1.0f, 0.85f, 0.15f, 0.48f) : ccc4f(1.0f, 0.90f, 0.25f, 0.32f),
                        isCoin ? ccc4f(1.0f, 0.92f, 0.30f, 0.95f) : ccc4f(1.0f, 0.55f, 0.90f, 0.88f),
                        0.75f
                    );
                }

                // 5. Solid & Lethal BorderBoxes (Hitboarders)
                for (const auto& border : snap.visibleBorders) {
                    if (border.kind == hitboarder::BorderKind::RedLethal) {
                        drawBox(
                            border.bounds,
                            ccc4f(0.95f, 0.18f, 0.22f, 0.38f),
                            ccc4f(1.0f, 0.28f, 0.32f, 0.95f),
                            0.85f
                        );
                    } else if (border.kind == hitboarder::BorderKind::BluePassablePlatform) {
                        drawBox(
                            border.bounds,
                            ccc4f(0.25f, 0.75f, 0.95f, 0.14f),
                            ccc4f(0.45f, 0.85f, 1.0f, 0.65f),
                            0.65f
                        );
                    } else {
                        drawBox(
                            border.bounds,
                            ccc4f(0.18f, 0.55f, 0.95f, 0.28f),
                            ccc4f(0.35f, 0.78f, 1.0f, 0.88f),
                            0.80f
                        );
                    }
                }

                // 6. Active Beam Search Ghost Branches
                for (const auto& ghost : snap.ghostBranches) {
                    drawBox(
                        ghost.outerHitbox(),
                        ccc4f(0.35f, 0.90f, 1.0f, 0.08f),
                        ccc4f(0.35f, 0.90f, 1.0f, 0.34f),
                        0.55f
                    );
                }

                // 7. Lead Player Trajectory Trail
                for (size_t i = 0; i + 1 < snap.trail.size(); ++i) {
                    m_liveGraphNode->drawSegment(
                        toScreen(snap.trail[i].x, snap.trail[i].y),
                        toScreen(snap.trail[i + 1].x, snap.trail[i + 1].y),
                        1.2f,
                        ccc4f(0.45f, 1.0f, 0.75f, 0.82f)
                    );
                }

                // 8. Lead Player Outer Hitbox (Green) + Inner Solid Core (Red)
                drawBox(
                    snap.leadPlayer.outerHitbox(),
                    ccc4f(0.15f, 0.95f, 0.35f, 0.42f),
                    ccc4f(0.25f, 1.0f, 0.45f, 1.0f),
                    1.15f
                );
                drawBox(
                    snap.leadPlayer.innerSolidHitbox(),
                    ccc4f(1.0f, 0.20f, 0.25f, 0.82f),
                    ccc4f(1.0f, 0.35f, 0.35f, 1.0f),
                    0.85f
                );

                if (snap.leadPlayer.isDual) {
                    drawBox(
                        snap.leadPlayer.dualOuterHitbox(),
                        ccc4f(0.25f, 0.85f, 1.0f, 0.38f),
                        ccc4f(0.40f, 0.92f, 1.0f, 1.0f),
                        1.0f
                    );
                    drawBox(
                        snap.leadPlayer.dualInnerHitbox(),
                        ccc4f(1.0f, 0.20f, 0.25f, 0.82f),
                        ccc4f(1.0f, 0.35f, 0.35f, 1.0f),
                        0.85f
                    );
                }
            }

            // Progress bar strip along bottom of preview box
            const float frac = std::clamp(prog.fraction, 0.05f, 0.98f);
            m_liveGraphNode->drawSegment(
                {graphX + 3.f, graphY + 2.5f},
                {graphX + 3.f + (graphW - 6.f) * frac, graphY + 2.5f},
                2.0f,
                ccc4f(0.35f, 0.95f, 0.65f, 0.95f)
            );
        }
    }

    // 3. Diff Graph mouse hover crosshair + percentage/time/rating tooltip
    if (!m_isAnalyzing && m_rightContent && m_hoverDrawNode && m_hoverTooltipBg && m_hoverTooltipLbl && m_activeGraphSeries.size() >= 2) {
        const float rightW = m_rightContent->getContentWidth();
        const float graphX = 14.f;
        const float graphY = 22.f;
        const float graphW = rightW - 56.f;
        const float graphH = 82.f;

        const CCPoint mouseWorld = geode::cocos::getMousePos();
        const CCPoint localPos = m_rightContent->convertToNodeSpace(mouseWorld);

        const bool insideX = (localPos.x >= graphX && localPos.x <= graphX + graphW);
        const bool insideY = (localPos.y >= graphY && localPos.y <= graphY + graphH);

        if (insideX && insideY) {
            const float innerLeft = graphX + 4.f;
            const float innerW = std::max(1.f, graphW - 8.f);
            const float u = std::clamp((localPos.x - innerLeft) / innerW, 0.f, 1.f);

            const size_t n = m_activeGraphSeries.size();
            const size_t idx = std::min(n - 1, static_cast<size_t>(std::round(u * static_cast<float>(n - 1))));
            const float snapU = static_cast<float>(idx) / static_cast<float>(n - 1);
            const float snapX = innerLeft + snapU * innerW;

            const double val = m_activeGraphSeries[idx];
            const double normY = (m_activeGraphMax > 0.0) ? std::clamp(val / m_activeGraphMax, 0.0, 1.0) : 0.0;
            const float snapY = graphY + 6.f + static_cast<float>(normY) * (graphH - 14.f);

            m_hoverDrawNode->clear();
            m_hoverDrawNode->drawSegment(
                {snapX, graphY + 2.f},
                {snapX, graphY + graphH - 2.f},
                1.0f,
                ccc4f(1.f, 1.f, 1.f, 0.55f)
            );
            m_hoverDrawNode->drawDot({snapX, snapY}, 3.0f, ccc4f(1.f, 0.92f, 0.35f, 1.0f));

            const double pct = static_cast<double>(snapU) * 100.0;
            std::string tipText;
            if (m_activeGraphDurationSec > 0.1) {
                const int totalSec = static_cast<int>(std::round(static_cast<double>(snapU) * m_activeGraphDurationSec));
                tipText = fmt::format("{:.0f}% ({}:{:02d}) | {:.2f}", pct, totalSec / 60, totalSec % 60, val);
            } else {
                tipText = fmt::format("{:.0f}% | {:.2f}", pct, val);
            }

            m_hoverTooltipLbl->setString(tipText.c_str());
            const float padX = 6.f;
            const float boxW = m_hoverTooltipLbl->getScaledContentWidth() + padX * 2.f;
            const float boxH = 15.f;

            float tipX = snapX - boxW * 0.5f;
            tipX = std::clamp(tipX, graphX + 2.f, graphX + graphW - boxW - 2.f);
            float tipY = (snapY + 18.f <= graphY + graphH - 2.f) ? (snapY + 6.f) : (snapY - boxH - 6.f);
            tipY = std::clamp(tipY, graphY + 2.f, graphY + graphH - boxH - 2.f);

            m_hoverTooltipBg->setContentSize({boxW, boxH});
            m_hoverTooltipBg->setPosition({tipX, tipY});
            m_hoverTooltipLbl->setPosition({tipX + boxW * 0.5f, tipY + boxH * 0.5f});

            m_hoverDrawNode->setVisible(true);
            m_hoverTooltipBg->setVisible(true);
            m_hoverTooltipLbl->setVisible(true);
        } else {
            m_hoverDrawNode->setVisible(false);
            m_hoverTooltipBg->setVisible(false);
            m_hoverTooltipLbl->setVisible(false);
        }
    }
}

void GeoDanPopup::rebuildContent(const std::optional<LevelAnalysisResult>& optResult) {
    m_leftContent->removeAllChildren();
    m_rightContent->removeAllChildren();
    m_skillScroll = nullptr;
    m_scrollThumb = nullptr;
    m_liveClipNode = nullptr;
    m_liveGraphNode = nullptr;
    m_hoverDrawNode = nullptr;
    m_hoverTooltipBg = nullptr;
    m_hoverTooltipLbl = nullptr;
    m_liveStatusLbl = nullptr;
    m_timeAnalyzeLbl = nullptr;
    m_activeGraphSeries.clear();
    m_activeGraphMax = 1.0;
    m_activeGraphDurationSec = 0.0;

    const float leftW = m_leftContent->getContentWidth();
    const float leftH = m_leftContent->getContentHeight();
    const float rightW = m_rightContent->getContentWidth();
    const float rightH = m_rightContent->getContentHeight();

    // =========================================================================
    // LEFT PANE
    // =========================================================================
    std::string lvlName = m_level ? std::string(m_level->m_levelName) : "Unknown Level";
    auto nameLabel = CCLabelBMFont::create(lvlName.c_str(), "bigFont.fnt");
    nameLabel->limitLabelWidth(leftW - 44.f, 0.55f, 0.25f);
    nameLabel->setPosition({leftW * 0.5f + 6.f, leftH - 38.f});
    m_leftContent->addChild(nameLabel);

    const bool hasValid = optResult.has_value() && optResult->dan.isValid;

    std::string spriteFile = hasValid
        ? fmt::format("{}"_spr, optResult->dan.badgeFilename)
        : std::string("01_1_mm.png"_spr);

    auto badgeSprite = CCSprite::create(spriteFile.c_str());
    if (!badgeSprite || !badgeSprite->getTexture() || badgeSprite->getContentWidth() <= 4.f) {
        badgeSprite = CCSprite::create("dan_icon.png"_spr);
    }
    if (badgeSprite) {
        const float targetW = 78.f;
        const float sc = targetW / std::max(1.f, badgeSprite->getContentWidth());
        badgeSprite->setScale(sc);
        badgeSprite->setPosition({56.f, leftH - 108.f});
        if (!hasValid) {
            badgeSprite->setOpacity(120);
        }
        m_leftContent->addChild(badgeSprite);
    }

    std::string tierText = hasValid ? optResult->dan.displayLabel : (m_isAnalyzing ? "Analyzing..." : "Unrated");
    std::string danNumText = hasValid ? fmt::format("{:.2f}", optResult->dan.danScore) : "--.--";

    auto tierLbl = CCLabelBMFont::create(tierText.c_str(), "goldFont.fnt");
    tierLbl->limitLabelWidth(92.f, 0.44f, 0.22f);
    tierLbl->setPosition({56.f, leftH - 146.f});
    m_leftContent->addChild(tierLbl);

    auto danNumLbl = CCLabelBMFont::create(danNumText.c_str(), "bigFont.fnt");
    danNumLbl->setScale(0.42f);
    danNumLbl->setPosition({56.f, leftH - 162.f});
    m_leftContent->addChild(danNumLbl);

    std::string odValText = hasValid ? fmt::format("{:.2f}", optResult->gdodcd.overallDemand) : "--.--";
    auto odValLbl = CCLabelBMFont::create(odValText.c_str(), "bigFont.fnt");
    odValLbl->limitLabelWidth(86.f, 0.68f, 0.30f);
    odValLbl->setPosition({150.f, leftH - 104.f});
    m_leftContent->addChild(odValLbl);

    auto odUnitLbl = CCLabelBMFont::create("OD", "bigFont.fnt");
    odUnitLbl->setScale(0.58f);
    odUnitLbl->setPosition({150.f, leftH - 128.f});
    m_leftContent->addChild(odUnitLbl);

    auto gdodcdWatermark = CCLabelBMFont::create("GDodc'd!", "chatFont.fnt");
    gdodcdWatermark->setScale(0.75f);
    gdodcdWatermark->setColor({185, 195, 215});
    gdodcdWatermark->setPosition({150.f, leftH - 148.f});
    m_leftContent->addChild(gdodcdWatermark);

    if (hasValid) {
        std::string ctx = fmt::format("Length: {}", gdodcd::lengthTagName(optResult->gdodcd.lengthTag));
        auto ctxLbl = CCLabelBMFont::create(ctx.c_str(), "chatFont.fnt");
        ctxLbl->limitLabelWidth(leftW - 24.f, 0.68f, 0.35f);
        ctxLbl->setColor({170, 225, 255});
        ctxLbl->setPosition({leftW * 0.5f, 76.f});
        m_leftContent->addChild(ctxLbl);
    } else if (optResult.has_value() && !optResult->hitboarder.statusMessage.empty()) {
        auto errLbl = CCLabelBMFont::create(optResult->hitboarder.statusMessage.c_str(), "chatFont.fnt");
        errLbl->limitLabelWidth(leftW - 20.f, 0.58f, 0.30f);
        errLbl->setColor({255, 160, 140});
        errLbl->setPosition({leftW * 0.5f, 76.f});
        m_leftContent->addChild(errLbl);
    }

    auto analyzeMenu = CCMenu::create();
    analyzeMenu->setPosition({leftW * 0.5f, 40.f});
    auto btnSpr = ButtonSprite::create(
        m_isAnalyzing ? "Analyzing..." : "Analyze!",
        130,
        true,
        "bigFont.fnt",
        "GJ_button_01.png",
        34.f,
        0.65f
    );
    auto analyzeBtn = CCMenuItemSpriteExtra::create(
        btnSpr,
        this,
        menu_selector(GeoDanPopup::onAnalyzeClicked)
    );
    analyzeBtn->setEnabled(!m_isAnalyzing);
    analyzeMenu->addChild(analyzeBtn);
    m_leftContent->addChild(analyzeMenu, 10);

    // =========================================================================
    // RIGHT PANE: Main Skillset Header + Cube Icon Gamemode Button
    // =========================================================================
    std::string mainHeader = "Main skillset: --";
    if (hasValid) {
        const auto mainId = optResult->gdodcd.mainSkillset;
        const double mainScore = optResult->gdodcd.skillsetScores[static_cast<size_t>(mainId)].score;
        mainHeader = fmt::format(
            "Main skillset: {} ({:.2f})",
            gdodcd::skillsetName(mainId),
            mainScore
        );
    }
    auto mainSkillLbl = CCLabelBMFont::create(mainHeader.c_str(), "bigFont.fnt");
    mainSkillLbl->setAnchorPoint({0.f, 0.5f});
    mainSkillLbl->limitLabelWidth(rightW - 112.f, 0.43f, 0.24f);
    mainSkillLbl->setPosition({14.f, rightH - 24.f});
    m_rightContent->addChild(mainSkillLbl);

    // Top-right: gameplay carries breakdown (cube). Separate from the graph.
    auto topMenu = CCMenu::create();
    topMenu->setPosition({0.f, 0.f});
    m_rightContent->addChild(topMenu, 10);
    auto breakdownBtn = CCMenuItemSpriteExtra::create(
        createCubeButtonBadge(),
        this,
        menu_selector(GeoDanPopup::onGamemodesClicked)
    );
    breakdownBtn->setPosition({rightW - 22.f, rightH - 23.f});
    topMenu->addChild(breakdownBtn);

    // Right-edge column from the sketch: zigzag (line/bar), avg, cube face (gamemode lines), cup (skillset lines).
    auto columnMenu = CCMenu::create();
    columnMenu->setPosition({0.f, 0.f});
    m_rightContent->addChild(columnMenu, 10);
    const float colX = rightW - 16.f;
    const float colTop = rightH - 60.f;
    const float colStep = 32.f;

    auto styleBtn = CCMenuItemSpriteExtra::create(
        createGraphStyleBadge(m_barGraph),
        this,
        menu_selector(GeoDanPopup::onGraphStyleToggleClicked)
    );
    styleBtn->setPosition({colX, colTop});
    columnMenu->addChild(styleBtn);

    auto avgLbl = CCLabelBMFont::create("avg", "chatFont.fnt");
    avgLbl->setScale(0.62f);
    avgLbl->setColor(m_showAverage ? ccc3(255, 255, 255) : ccc3(110, 115, 125));
    auto avgBtn = CCMenuItemSpriteExtra::create(
        avgLbl,
        this,
        menu_selector(GeoDanPopup::onAverageToggleClicked)
    );
    avgBtn->setPosition({colX, colTop - colStep});
    columnMenu->addChild(avgBtn);

    auto cubeFace = createCubeButtonBadge();
    addDisabledX(cubeFace, m_showGamemodeLines);
    auto gamemodeBtn = CCMenuItemSpriteExtra::create(
        cubeFace,
        this,
        menu_selector(GeoDanPopup::onCubeToggleClicked)
    );
    gamemodeBtn->setPosition({colX, colTop - 2.f * colStep});
    columnMenu->addChild(gamemodeBtn);

    auto trophyBtn = CCMenuItemSpriteExtra::create(
        createTrophyBadge(m_showSkillsetLines),
        this,
        menu_selector(GeoDanPopup::onTrophyToggleClicked)
    );
    trophyBtn->setPosition({colX, colTop - 3.f * colStep});
    columnMenu->addChild(trophyBtn);

    // =========================================================================
    // RIGHT PANE: Horizontal Skillset Scrollbar (Skillsets ONLY — Gamemodes & Memory excluded)
    // =========================================================================
    std::vector<gdodcd::SkillsetBar> orderedSkills;
    orderedSkills.reserve(gdodcd::kSkillsetCount);
    for (size_t i = 0; i < gdodcd::kSkillsetCount; ++i) {
        const auto id = static_cast<gdodcd::SkillsetId>(i);
        if (id == gdodcd::SkillsetId::Overall ||
            id == gdodcd::SkillsetId::Memory ||
            gdodcd::isGamemodeSkillset(id)) {
            continue;
        }
        if (hasValid) {
            orderedSkills.push_back(optResult->gdodcd.skillsetScores[i]);
        } else {
            orderedSkills.push_back(gdodcd::SkillsetBar{id, 0.0, 0.0, {}});
        }
    }

    std::stable_sort(orderedSkills.begin(), orderedSkills.end(),
        [](const gdodcd::SkillsetBar& a, const gdodcd::SkillsetBar& b) {
            const bool aActive = a.score > 0.1;
            const bool bActive = b.score > 0.1;
            if (aActive != bActive) return aActive > bActive;
            return a.score > b.score;
        });

    const float scrollX = 14.f;
    const float scrollY = 122.f;
    const float scrollW = rightW - 56.f;
    const float scrollH = 112.f;

    auto scrollBg = CCLayerColor::create({15, 18, 28, 120}, scrollW, scrollH);
    scrollBg->setPosition({scrollX, scrollY});
    m_rightContent->addChild(scrollBg, 1);

    auto scroll = ScrollLayer::create({scrollW, scrollH}, true, false);
    scroll->setPosition({scrollX, scrollY});
    m_rightContent->addChild(scroll, 3);
    m_skillScroll = scroll;

    constexpr int kRows = 5;
    const int numCols = static_cast<int>((orderedSkills.size() + kRows - 1) / kRows);
    const float colWidth = 112.f;
    const float totalContentW = std::max(scrollW, static_cast<float>(numCols) * colWidth + 12.f);

    scroll->m_contentLayer->setContentSize({totalContentW, scrollH});

    auto skillMenu = CCMenu::create();
    skillMenu->setPosition({0.f, 0.f});
    skillMenu->setContentSize({totalContentW, scrollH});
    scroll->m_contentLayer->addChild(skillMenu);

    for (size_t idx = 0; idx < orderedSkills.size(); ++idx) {
        const int col = static_cast<int>(idx / kRows);
        const int row = static_cast<int>(idx % kRows);

        const auto& bar = orderedSkills[idx];
        const bool isFeatured = hasValid && (bar.score > 0.1);

        const float itemX = 6.f + static_cast<float>(col) * colWidth;
        const float itemY = scrollH - 12.f - static_cast<float>(row) * 21.f;

        std::string entryStr = isFeatured
            ? fmt::format("{}: {:.2f}", gdodcd::skillsetName(bar.id), bar.score)
            : fmt::format("{}: --", gdodcd::skillsetName(bar.id));

        auto itemLbl = CCLabelBMFont::create(entryStr.c_str(), "chatFont.fnt");
        itemLbl->limitLabelWidth(colWidth - 8.f, 0.68f, 0.35f);

        if (isFeatured) {
            itemLbl->setColor(toColor3B(seriesColorFor(static_cast<size_t>(bar.id))));
        } else {
            itemLbl->setColor({115, 120, 130});
            itemLbl->setOpacity(155);
        }

        auto itemBtn = CCMenuItemSpriteExtra::create(
            itemLbl,
            this,
            menu_selector(GeoDanPopup::onSkillsetGraphSelected)
        );
        itemBtn->setTag(static_cast<int>(bar.id));
        itemBtn->setAnchorPoint({0.f, 0.5f});
        itemBtn->setPosition({itemX, itemY});
        skillMenu->addChild(itemBtn);
    }

    const float trackW = scrollW;
    auto scrollTrack = CCLayerColor::create({25, 30, 42, 210}, trackW, 6.f);
    scrollTrack->setPosition({scrollX, scrollY - 10.f});
    m_rightContent->addChild(scrollTrack, 2);

    const float thumbRatio = std::clamp(scrollW / totalContentW, 0.25f, 1.0f);
    const float thumbW = trackW * thumbRatio;
    m_scrollThumb = CCLayerColor::create({120, 205, 255, 235}, thumbW, 6.f);
    m_scrollThumb->setPosition({scrollX, scrollY - 10.f});
    m_rightContent->addChild(m_scrollThumb, 3);

    // =========================================================================
    // BOTTOM RIGHT: "Diff Graph" Line Chart + Live Analysis Debug Preview
    // =========================================================================
    const float graphX = 14.f;
    const float graphY = 22.f;
    const float graphW = rightW - 56.f;
    const float graphH = 82.f;

    auto graphBox = CCLayerColor::create({16, 20, 32, 185}, graphW, graphH);
    graphBox->setPosition({graphX, graphY});
    m_rightContent->addChild(graphBox, 1);

    auto graphBorder = CCDrawNode::create();
    CCPoint boxVerts[4] = {
        {graphX, graphY},
        {graphX + graphW, graphY},
        {graphX + graphW, graphY + graphH},
        {graphX, graphY + graphH}
    };
    graphBorder->drawPolygon(
        boxVerts,
        4,
        ccc4f(0.f, 0.f, 0.f, 0.f),
        1.0f,
        ccc4f(1.f, 1.f, 1.f, 0.45f)
    );
    m_rightContent->addChild(graphBorder, 4);

    if (m_isAnalyzing) {
        // The live preview can be turned off in the mod settings; the status and timer stay on.
        const bool showLivePreview = Mod::get()->getSettingValue<bool>("show-live-preview");
        if (showLivePreview) {
            m_liveGraphNode = CCDrawNode::create();
            m_rightContent->addChild(m_liveGraphNode, 3);
        }

        m_liveStatusLbl = CCLabelBMFont::create("Stage 1/4: Starting simulation...", "chatFont.fnt");
        m_liveStatusLbl->limitLabelWidth(graphW - 14.f, 0.56f, 0.30f);
        m_liveStatusLbl->setColor({150, 235, 195});
        m_liveStatusLbl->setPosition({graphX + graphW * 0.5f, graphY + graphH - 12.f});
        m_rightContent->addChild(m_liveStatusLbl, 5);

        m_timeAnalyzeLbl = CCLabelBMFont::create("TIME TO ANALYZE: 0.0s", "chatFont.fnt");
        m_timeAnalyzeLbl->setAnchorPoint({0.f, 0.5f});
        m_timeAnalyzeLbl->setScale(0.50f);
        m_timeAnalyzeLbl->setColor({180, 195, 220});
        m_timeAnalyzeLbl->setPosition({graphX, 12.f});
        m_rightContent->addChild(m_timeAnalyzeLbl, 4);
    } else if (hasValid) {
        // Every visible gamemode and skillset series, drawn as lines or bars.
        struct DrawSeries {
            std::vector<double> values;
            ccColor4F color;
        };
        std::vector<DrawSeries> drawSeries;
        for (size_t i = 0; i < gdodcd::kSkillsetCount; ++i) {
            const auto id = static_cast<gdodcd::SkillsetId>(i);
            if (id == gdodcd::SkillsetId::Overall || id == gdodcd::SkillsetId::Memory) continue;
            const bool isGamemode = gdodcd::isGamemodeSkillset(id);
            if (isGamemode && !m_showGamemodeLines) continue;
            if (!isGamemode && !m_showSkillsetLines) continue;
            const auto& values = optResult->gdodcd.skillsetScores[i].sliceGraph;
            if (values.size() < 2) continue;
            drawSeries.push_back({values, seriesColorFor(i)});
        }

        // Average line: Overall's per-slice graph, falling back to slice demand.
        std::vector<double> avgSeries =
            optResult->gdodcd.skillsetScores[static_cast<size_t>(gdodcd::SkillsetId::Overall)].sliceGraph;
        if (avgSeries.empty()) {
            avgSeries.reserve(optResult->gdodcd.slices.size());
            for (const auto& s : optResult->gdodcd.slices) {
                avgSeries.push_back(s.sliceDemand);
            }
        }

        if (avgSeries.size() >= 2) {
            double maxVal = 1.0;
            for (double v : avgSeries) {
                maxVal = std::max(maxVal, v);
            }
            for (const auto& ds : drawSeries) {
                for (double v : ds.values) {
                    maxVal = std::max(maxVal, v);
                }
            }

            auto yFor = [&](double v) {
                return graphY + 6.f + static_cast<float>(std::clamp(v / maxVal, 0.0, 1.0)) * (graphH - 14.f);
            };
            auto xFor = [&](size_t i, size_t n) {
                return graphX + 4.f + (static_cast<float>(i) / static_cast<float>(n - 1)) * (graphW - 8.f);
            };

            auto seriesNode = CCDrawNode::create();
            for (const auto& ds : drawSeries) {
                const size_t n = ds.values.size();
                if (m_barGraph) {
                    const float slotW = (graphW - 8.f) / static_cast<float>(n);
                    const float halfBar = std::max(1.f, slotW * 0.8f) * 0.5f;
                    const float baseY = graphY + 6.f;
                    ccColor4F fill = ds.color;
                    fill.a = 0.55f;
                    for (size_t i = 0; i < n; ++i) {
                        const float cx = xFor(i, n);
                        const float top = yFor(ds.values[i]);
                        CCPoint bar[4] = {
                            {cx - halfBar, baseY}, {cx + halfBar, baseY},
                            {cx + halfBar, top},   {cx - halfBar, top}
                        };
                        seriesNode->drawPolygon(bar, 4, fill, 0.f, ccc4f(0.f, 0.f, 0.f, 0.f));
                    }
                } else {
                    for (size_t i = 0; i + 1 < n; ++i) {
                        seriesNode->drawSegment(
                            {xFor(i, n), yFor(ds.values[i])},
                            {xFor(i + 1, n), yFor(ds.values[i + 1])},
                            1.35f, ds.color);
                    }
                }
            }
            m_rightContent->addChild(seriesNode, 3);

            // Average line: hidden unless the "avg" button is on. Thin, drawn above the series.
            if (m_showAverage) {
                auto avgNode = CCDrawNode::create();
                const size_t na = avgSeries.size();
                const ccColor4F avgCol = ccc4f(1.f, 1.f, 1.f, 0.9f);
                for (size_t i = 0; i + 1 < na; ++i) {
                    avgNode->drawSegment(
                        {xFor(i, na), yFor(avgSeries[i])},
                        {xFor(i + 1, na), yFor(avgSeries[i + 1])},
                        1.4f, avgCol);
                }
                m_rightContent->addChild(avgNode, 4);
            }

            m_activeGraphSeries = avgSeries;
            m_activeGraphMax = maxVal;
            if (!optResult->gdodcd.slices.empty()) {
                m_activeGraphDurationSec = optResult->gdodcd.slices.back().endTimeSec;
            }
            if (m_activeGraphDurationSec <= 0.1) {
                m_activeGraphDurationSec = optResult->hitboarder.metadata.estimatedDurationSec;
            }

            m_hoverDrawNode = CCDrawNode::create();
            m_hoverDrawNode->setVisible(false);
            m_rightContent->addChild(m_hoverDrawNode, 5);

            m_hoverTooltipBg = CCLayerColor::create({10, 14, 24, 230}, 70.f, 15.f);
            m_hoverTooltipBg->setVisible(false);
            m_rightContent->addChild(m_hoverTooltipBg, 6);

            m_hoverTooltipLbl = CCLabelBMFont::create("0% | 0.00", "chatFont.fnt");
            m_hoverTooltipLbl->setScale(0.56f);
            m_hoverTooltipLbl->setColor({255, 245, 190});
            m_hoverTooltipLbl->setVisible(false);
            m_rightContent->addChild(m_hoverTooltipLbl, 7);
        }

        if (optResult->gdodcd.analysisDurationSec > 0.001) {
            std::string durStr = fmt::format("TIME: {:.2f}s", optResult->gdodcd.analysisDurationSec);
            auto durLbl = CCLabelBMFont::create(durStr.c_str(), "chatFont.fnt");
            durLbl->setAnchorPoint({0.f, 0.5f});
            durLbl->setScale(0.50f);
            durLbl->setColor({165, 180, 205});
            durLbl->setPosition({graphX, 12.f});
            m_rightContent->addChild(durLbl, 4);
        }
    } else {
        auto emptyGraphLbl = CCLabelBMFont::create("Click Analyze! to generate graph", "chatFont.fnt");
        emptyGraphLbl->setScale(0.62f);
        emptyGraphLbl->setColor({150, 160, 180});
        emptyGraphLbl->setPosition({graphX + graphW * 0.5f, graphY + graphH * 0.5f});
        m_rightContent->addChild(emptyGraphLbl, 3);
    }

    std::string captionStr = (hasValid && m_selectedGraphSkill != gdodcd::SkillsetId::Overall)
        ? fmt::format("Diff Graph ({})", gdodcd::skillsetName(m_selectedGraphSkill))
        : std::string("Diff Graph");
    auto diffGraphCaption = CCLabelBMFont::create(captionStr.c_str(), "chatFont.fnt");
    diffGraphCaption->setScale(0.66f);
    diffGraphCaption->setPosition({graphX + graphW * 0.62f, 12.f});
    m_rightContent->addChild(diffGraphCaption, 4);
}

void GeoDanPopup::onSkillsetGraphSelected(CCObject* sender) {
    if (!m_currentResult.has_value() || !m_currentResult->gdodcd.isValid) return;

    auto node = static_cast<CCNode*>(sender);
    const auto clickedId = static_cast<gdodcd::SkillsetId>(node->getTag());

    // Toggle back to Overall if clicking the already-selected skillset
    if (m_selectedGraphSkill == clickedId) {
        m_selectedGraphSkill = gdodcd::SkillsetId::Overall;
    } else {
        m_selectedGraphSkill = clickedId;
    }
    this->rebuildContent(m_currentResult);
}

// Gamemode lines (cube) and skillset lines (trophy) cannot both be off: the last one stays on.
void GeoDanPopup::onCubeToggleClicked(CCObject*) {
    if (m_showGamemodeLines && !m_showSkillsetLines) return;
    m_showGamemodeLines = !m_showGamemodeLines;
    this->rebuildContent(m_currentResult);
}

void GeoDanPopup::onAverageToggleClicked(CCObject*) {
    m_showAverage = !m_showAverage;
    this->rebuildContent(m_currentResult);
}

void GeoDanPopup::onTrophyToggleClicked(CCObject*) {
    if (m_showSkillsetLines && !m_showGamemodeLines) return;
    m_showSkillsetLines = !m_showSkillsetLines;
    this->rebuildContent(m_currentResult);
}

void GeoDanPopup::onGraphStyleToggleClicked(CCObject*) {
    m_barGraph = !m_barGraph;
    this->rebuildContent(m_currentResult);
}

void GeoDanPopup::onGamemodesClicked(CCObject*) {
    if (m_currentResult.has_value() && m_currentResult->gdodcd.isValid) {
        GamemodeBreakdownPopup::create(m_currentResult->gdodcd, true)->show();
    } else {
        gdodcd::GDodcdProfile emptyProfile{};
        GamemodeBreakdownPopup::create(emptyProfile, false)->show();
    }
}

void GeoDanPopup::onAnalyzeClicked(CCObject*) {
    if (!m_level || m_isAnalyzing) return;

    std::string rawLevel = extractDecompressedLevelString(m_level);
    if (rawLevel.empty()) {
        FLAlertLayer::create(
            "GeoDan",
            "Level data is not downloaded yet. Wait for the level to finish loading and try again.",
            "OK"
        )->show();
        return;
    }

    std::string audioPath = resolveLevelAudioPath(m_level);

    m_isAnalyzing = true;
    m_analyzeElapsedSec = 0.f;
    m_selectedGraphSkill = gdodcd::SkillsetId::Overall;
    this->rebuildContent(std::nullopt);

    const int64_t lvlId = static_cast<int64_t>(m_level->m_levelID);
    const std::string lvlName = m_level->m_levelName;
    WeakRef<GeoDanPopup> selfRef = this;

    GeoDanEngine::get().analyzeAsync(
        std::move(rawLevel),
        lvlId,
        lvlName,
        [selfRef](LevelAnalysisResult result) {
            Loader::get()->queueInMainThread([selfRef, res = std::move(result)]() mutable {
                if (auto self = selfRef.lock()) {
                    self->m_isAnalyzing = false;
                    self->m_currentResult = std::move(res);
                    self->rebuildContent(self->m_currentResult);
                }
            });
        },
        AnalysisRequestOptions{
            .forceRecompute = true,
            .audioFilePath = std::move(audioPath)
        }
    );
}

void GeoDanPopup::onInfoClicked(CCObject*) {
    FLAlertLayer::create(
        "About GeoDan & GDodc'd",
        "<cy>GeoDan</c> simulates levels at <cg>240 TPS</c> to assign an osu!mania-inspired <co>Dan Tier</c> (1st Dan to Kappa).\n"
        "<cb>GDodc'd!</c> builds per-skillset graphs and averages them into <cj>Overall Difficulty (OD)</c>. Click any skillset to inspect its graph, or click the <cg>Cube icon</c> for gamemode stats!",
        "OK"
    )->show();
}

} // namespace geodan::ui
