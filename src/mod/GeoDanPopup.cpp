#include "GeoDanPopup.hpp"
#include "DanButtonHelper.hpp"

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
    const float scrollW = rightW - 28.f;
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
        const bool isSelectedGraph = hasValid && (m_selectedGraphSkill == bar.id);

        const float itemX = 6.f + static_cast<float>(col) * colWidth;
        const float itemY = scrollH - 12.f - static_cast<float>(row) * 21.f;

        std::string entryStr = isFeatured
            ? fmt::format("{}: {:.2f}", gdodcd::skillsetName(bar.id), bar.score)
            : fmt::format("{}: --", gdodcd::skillsetName(bar.id));

        auto itemLbl = CCLabelBMFont::create(entryStr.c_str(), "chatFont.fnt");
        itemLbl->limitLabelWidth(colWidth - 8.f, 0.68f, 0.35f);

        if (isSelectedGraph) {
            itemLbl->setColor({110, 225, 255});
        } else if (isFeatured) {
            itemLbl->setColor({255, 255, 255});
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
    const float graphW = rightW - 28.f;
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
        auto stencil = CCLayerColor::create({255, 255, 255, 255}, graphW - 2.f, graphH - 2.f);
        stencil->setPosition({graphX + 1.f, graphY + 1.f});
        m_liveClipNode = CCClippingNode::create(stencil);
        m_liveClipNode->setAlphaThreshold(0.5f);
        m_rightContent->addChild(m_liveClipNode, 3);

        m_liveGraphNode = CCDrawNode::create();
        m_liveClipNode->addChild(m_liveGraphNode, 1);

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
        // Select either Overall averaged graph or the clicked skillset's individual graph
        const auto& chosenBar = optResult->gdodcd.skillsetScores[static_cast<size_t>(m_selectedGraphSkill)];
        std::vector<double> series = chosenBar.sliceGraph;
        if (series.empty()) {
            series.reserve(optResult->gdodcd.slices.size());
            for (const auto& s : optResult->gdodcd.slices) {
                series.push_back(s.sliceDemand);
            }
        }

        if (series.size() >= 2) {
            double maxVal = 1.0;
            for (double v : series) {
                maxVal = std::max(maxVal, v);
            }

            auto curveNode = CCDrawNode::create();
            const size_t n = series.size();
            const ccColor4F lineCol = (m_selectedGraphSkill == gdodcd::SkillsetId::Overall)
                ? ccc4f(0.35f, 0.85f, 1.0f, 0.95f)
                : ccc4f(0.45f, 0.98f, 0.68f, 0.95f);

            for (size_t i = 0; i + 1 < n; ++i) {
                const float x1 = graphX + 4.f + (static_cast<float>(i) / static_cast<float>(n - 1)) * (graphW - 8.f);
                const float y1 = graphY + 6.f + static_cast<float>(series[i] / maxVal) * (graphH - 14.f);

                const float x2 = graphX + 4.f + (static_cast<float>(i + 1) / static_cast<float>(n - 1)) * (graphW - 8.f);
                const float y2 = graphY + 6.f + static_cast<float>(series[i + 1] / maxVal) * (graphH - 14.f);

                curveNode->drawSegment({x1, y1}, {x2, y2}, 1.35f, lineCol);
            }
            m_rightContent->addChild(curveNode, 3);

            m_activeGraphSeries = series;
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

    auto opts = buildAnalysisRequestOptions(m_level, true);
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
        std::move(opts)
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
