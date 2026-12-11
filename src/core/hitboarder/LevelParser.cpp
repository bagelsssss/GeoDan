#include "LevelParser.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <unordered_set>

namespace geodan::hitboarder {

namespace {

bool parseDouble(std::string_view sv, double& out) noexcept {
    if (sv.empty()) return false;
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), out);
    return ec == std::errc{};
}

bool parseInt(std::string_view sv, int32_t& out) noexcept {
    if (sv.empty()) return false;
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), out);
    return ec == std::errc{};
}

Gamemode mapHeaderGamemode(int32_t code) noexcept {
    switch (code) {
        case 0: return Gamemode::Cube;
        case 1: return Gamemode::Ship;
        case 2: return Gamemode::Ball;
        case 3: return Gamemode::UFO;
        case 4: return Gamemode::Wave;
        case 5: return Gamemode::Robot;
        case 6: return Gamemode::Spider;
        case 7: return Gamemode::NewSwing;
        default: return Gamemode::Cube;
    }
}

SpeedTier mapHeaderSpeed(int32_t code) noexcept {
    switch (code) {
        case 1: return SpeedTier::Slow0_5x;
        case 0: return SpeedTier::Normal1x;
        case 2: return SpeedTier::Fast2x;
        case 3: return SpeedTier::Faster3x;
        case 4: return SpeedTier::Fastest4x;
        default: return SpeedTier::Normal1x;
    }
}

bool isSpikeOrHazardId(int32_t id) noexcept {
    switch (id) {
        // Standard spikes, half-spikes, small spikes, ground spikes, thorns
        case 8: case 9: case 39: case 103: case 135:
        case 144: case 145: case 177: case 178: case 179:
        case 216: case 217: case 218: case 392: case 421: case 422:
        case 458: case 459: case 720: case 1715: case 1716: case 1717: case 1718:
        // Saws, gears, blades, fireballs, lethal monsters
        case 88: case 89: case 98: case 183: case 184: case 185:
        case 186: case 187: case 188: case 397: case 398: case 399:
        case 678: case 679: case 680: case 740: case 741: case 742:
        case 1619: case 1620: case 1705: case 1706: case 1707:
        case 1734: case 1735: case 1736:
            return true;
        default:
            return false;
    }
}

bool isStandardSolidBlockId(int32_t id) noexcept {
    switch (id) {
        // Basic 1x1 solid blocks, grid blocks, colored blocks, outlines, pillars
        case 1: case 2: case 3: case 4: case 5: case 6: case 7:
        case 40: case 62: case 63: case 64: case 65: case 66: case 67:
        case 68: case 69: case 70: case 71: case 72: case 73: case 74:
        case 75: case 76: case 77: case 78: case 79: case 80: case 81:
        case 82: case 83: case 90: case 91: case 92: case 93: case 94:
        case 95: case 96: case 97: case 99: case 100: case 101: case 102:
        case 106: case 107: case 108: case 109: case 110: case 111:
        case 112: case 113: case 114: case 115: case 116: case 117:
        case 118: case 119: case 120: case 121: case 122: case 123:
        case 124: case 125: case 126: case 127: case 128: case 129:
        case 130: case 131: case 137: case 138: case 139: case 142:
        case 143: case 146: case 147: case 148: case 149: case 150:
        case 151: case 152: case 153: case 154: case 155: case 156:
        case 157: case 158: case 159: case 160: case 161: case 162:
        case 163: case 164: case 165: case 166: case 167: case 168:
        case 169: case 170: case 171: case 172: case 173: case 174:
        case 175: case 176: case 180: case 181: case 182: case 189:
        case 190: case 191: case 192: case 193: case 194: case 195:
        case 196: case 197: case 198: case 199: case 207: case 208:
        case 209: case 210: case 211: case 212: case 213: case 215:
        case 219: case 220: case 243: case 244: case 247: case 248:
        case 249: case 250: case 251: case 252: case 253: case 254:
        case 259: case 260: case 261: case 262: case 266: case 267:
        case 268: case 269: case 270: case 271: case 272: case 273:
        case 274: case 275: case 276: case 277: case 278: case 279:
        case 280: case 281: case 282: case 283: case 284: case 285:
        case 286: case 287: case 288: case 467: case 468: case 469:
        case 470: case 471: case 472: case 503: case 504: case 505:
        case 578: case 579: case 580: case 581: case 653: case 654:
        case 655: case 656: case 657: case 658: case 659: case 660:
        case 661: case 662: case 663: case 664: case 709: case 710:
        case 711: case 712: case 713: case 714: case 715: case 716:
        case 717: case 718: case 719: case 726: case 727: case 728:
        case 729: case 730: case 731: case 732: case 733: case 734:
        case 735: case 736: case 738: case 739: case 916: case 917:
        case 945: case 946: case 947: case 948: case 949: case 950:
        case 951: case 952: case 953: case 954: case 955: case 956:
        case 957: case 958: case 959: case 960: case 961: case 962:
        case 963: case 964: case 965: case 966: case 967: case 968:
        case 969: case 970: case 971: case 972: case 973: case 974:
        case 975: case 976: case 977: case 978: case 979: case 980:
        case 981: case 982: case 983: case 984: case 985: case 986:
        case 987: case 988: case 989: case 990: case 991: case 992:
        case 993: case 994: case 995: case 996: case 997: case 998:
        case 999: case 1000: case 1155: case 1156: case 1157:
        case 1158: case 1159: case 1160: case 1161: case 1162:
        case 1163: case 1164: case 1165: case 1166: case 1167:
        case 1168: case 1169: case 1170: case 1171: case 1172:
        case 1173: case 1174: case 1175: case 1176: case 1177:
        case 1178: case 1179: case 1180: case 1181: case 1182:
        case 1183: case 1184: case 1185: case 1186: case 1187:
        case 1188: case 1189: case 1190: case 1191: case 1192:
        case 1193: case 1194: case 1195: case 1196: case 1197:
        case 1198: case 1199: case 1200:
            return true;
        default:
            return false;
    }
}

bool isSlabOrPlatformId(int32_t id) noexcept {
    switch (id) {
        case 40: case 41: case 42: case 43: case 44:
        case 61: case 134: case 136: case 140: case 141:
        case 204: case 205: case 206: case 263: case 264:
        case 265: case 461: case 462: case 463: case 464:
        case 465: case 466: case 737: case 1964:
            return true;
        default:
            return false;
    }
}

bool isSlopeId(int32_t id) noexcept {
    switch (id) {
        case 289: case 290: case 291: case 292: case 293:
        case 294: case 295: case 296: case 297: case 298:
        case 299: case 300: case 301: case 302: case 303:
        case 304: case 305: case 306: case 307: case 308:
        case 309: case 310: case 311: case 312: case 313:
        case 314: case 315: case 316: case 317: case 318:
        case 319: case 320: case 321: case 322: case 323:
        case 324: case 325: case 326: case 327: case 328:
        case 329: case 330: case 331: case 332: case 333:
        case 334: case 335: case 336: case 337: case 338:
        case 339: case 340: case 341: case 342: case 343:
        case 344: case 345: case 346: case 347: case 348:
        case 349: case 350: case 351: case 352: case 353:
        case 354: case 355: case 356: case 357: case 358:
        case 359: case 360: case 361: case 362: case 363:
        case 364: case 365: case 366: case 367: case 368:
        case 369: case 370: case 371: case 372: case 373:
        case 374: case 375: case 376: case 377: case 378:
        case 379: case 380: case 381: case 382: case 383:
        case 384: case 385: case 386: case 387: case 388:
        case 389: case 390: case 391:
        case 665: case 666: case 693: case 694:
        case 1338: case 1339:
        case 1743: case 1744: case 1745: case 1746:
        case 1747: case 1748: case 1749: case 1750:
            return true;
        default:
            return false;
    }
}

PortalKind mapPortalId(int32_t id) noexcept {
    switch (id) {
        case 10:   return PortalKind::GravityNormal;
        case 11:   return PortalKind::GravityFlipped;
        case 12:   return PortalKind::ModeCube;
        case 13:   return PortalKind::ModeShip;
        case 45:   return PortalKind::MirrorOn;
        case 46:   return PortalKind::MirrorOff;
        case 47:   return PortalKind::ModeBall;
        case 99:   return PortalKind::SizeNormal;
        case 101:  return PortalKind::SizeMini;
        case 111:  return PortalKind::ModeUFO;
        case 200:  return PortalKind::Speed0_5x;
        case 201:  return PortalKind::Speed1x;
        case 202:  return PortalKind::Speed2x;
        case 203:  return PortalKind::Speed3x;
        case 1334: return PortalKind::Speed4x;
        case 286:  return PortalKind::DualOn;
        case 287:  return PortalKind::DualOff;
        case 660:  return PortalKind::ModeWave;
        case 745:  return PortalKind::ModeRobot;
        case 747:  return PortalKind::TeleportIn;
        case 749:  return PortalKind::TeleportOut;
        case 1331: return PortalKind::ModeSpider;
        case 1933: return PortalKind::ModeNewSwing;
        case 1917: return PortalKind::DirectionReverse;
        case 2900:
        case 2901: return PortalKind::DirectionUp;
        default:   return PortalKind::None;
    }
}

InteractiveKind mapInteractiveId(int32_t id) noexcept {
    switch (id) {
        // Orbs
        case 36:   return InteractiveKind::YellowOrb;
        case 84:   return InteractiveKind::BlueOrb;
        case 141:  return InteractiveKind::PinkOrb;
        case 1022: return InteractiveKind::GreenOrb;
        case 1330: return InteractiveKind::BlackOrb;
        case 1333: return InteractiveKind::RedOrb;
        case 1704: return InteractiveKind::SpiderOrb;
        case 1751: return InteractiveKind::DashOrb;
        case 3004: return InteractiveKind::SpiderOrb;
        // Pads
        case 35:   return InteractiveKind::YellowPad;
        case 67:   return InteractiveKind::BluePad;
        case 140:  return InteractiveKind::PinkPad;
        case 1332: return InteractiveKind::RedPad;
        case 1932: return InteractiveKind::SpiderPad;
        case 3005: return InteractiveKind::SpiderPad;
        // Coins
        case 142:
        case 1329: return InteractiveKind::SecretOrUserCoin;
        // Special Gameplay Modifier Blocks (H, J, D, S)
        case 1859: return InteractiveKind::HBlockModifier;
        case 1813: return InteractiveKind::JBlockModifier;
        case 1755: return InteractiveKind::DBlockModifier;
        case 1815: case 1829: return InteractiveKind::SBlockModifier;
        // Dynamic Group Triggers handled explicitly by PhysicsEngine
        case 901:  return InteractiveKind::MoveTrigger;
        case 1049: return InteractiveKind::ToggleTrigger;
        // Other Triggers (Alpha, Pulse, Spawn, Collision, Touch, Count, Item, etc.)
        case 29: case 30: case 104: case 105: case 221: case 717: case 718:
        case 743: case 744: case 899: case 900: case 915:
        case 1006: case 1007: case 1268: case 1346: case 1347:
        case 1520: case 1585: case 1595: case 1611: case 1612: case 1613:
        case 1616: case 1811: case 1812: case 1814: case 1816:
        case 1817: case 1912: case 1913: case 1914: case 1916: case 1917:
        case 1931: case 1934: case 1935: case 2067: case 2068: case 2899:
        case 2900: case 2901: case 2903: case 2904: case 2905: case 2907:
        case 2909: case 2910: case 2911: case 2912: case 2913: case 2914:
        case 2915: case 2916: case 2917: case 2919: case 2920: case 2921:
        case 2922: case 2923: case 2924: case 2999: case 3006: case 3007:
        case 3008: case 3009: case 3010: case 3011: case 3016: case 3017:
        case 3018: case 3019: case 3020: case 3021: case 3022: case 3023:
        case 3024: case 3029: case 3030: case 3031: case 3033: case 3600:
        case 3602: case 3603: case 3604: case 3605: case 3606: case 3607:
        case 3608: case 3609: case 3612: case 3613: case 3614: case 3615:
        case 3617: case 3618: case 3619: case 3620: case 3640: case 3641:
        case 3642: case 3643: case 3660: case 3661: case 3662:
            return InteractiveKind::Trigger;
        default:
            return InteractiveKind::None;
    }
}

} // namespace

uint64_t LevelParser::computeFNV1a64(std::string_view data) noexcept {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : data) {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash;
}

HitboarderSummary LevelParser::parseRawLevelString(
    std::string_view rawLevelData,
    int64_t levelId,
    std::string_view levelName
) {
    HitboarderSummary summary;
    summary.metadata.levelId = levelId;
    summary.metadata.levelName = std::string(levelName);
    summary.metadata.objectHash = computeFNV1a64(rawLevelData);

    if (rawLevelData.empty()) {
        summary.status = AnalysisStatus::EmptyLevel;
        summary.statusMessage = "Raw level string is empty.";
        return summary;
    }

    size_t pos = 0;
    uint32_t objIndex = 0;
    bool firstSegment = true;

    while (pos < rawLevelData.size()) {
        size_t semi = rawLevelData.find(';', pos);
        std::string_view segment = (semi == std::string_view::npos)
            ? rawLevelData.substr(pos)
            : rawLevelData.substr(pos, semi - pos);

        if (!segment.empty()) {
            // The first segment is typically the level settings header (starts with kA or kS)
            if (firstSegment && (segment.starts_with("kA") || segment.starts_with("kS"))) {
                parseHeaderTokens(segment, summary.metadata);
            } else {
                parseObjectTokens(segment, objIndex++, summary);
            }
        }
        firstSegment = false;

        if (semi == std::string_view::npos) break;
        pos = semi + 1;
    }

    summary.metadata.totalObjectCount = objIndex;

    // Platformer Mode Gate (2.2)
    if (summary.metadata.isPlatformer) {
        summary.status = AnalysisStatus::UnsupportedPlatformer;
        summary.statusMessage = "2.2 Platformer levels are excluded in GeoDan v1.";
        return summary;
    }

    if (summary.metadata.totalObjectCount == 0) {
        summary.status = AnalysisStatus::EmptyLevel;
        summary.statusMessage = "Level contains zero objects.";
        return summary;
    }

    // Sort spatial elements left-to-right by minX for deterministic sweep
    auto sortByMinX = [](const auto& a, const auto& b) {
        return a.bounds.minX < b.bounds.minX;
    };
    std::sort(summary.borders.begin(), summary.borders.end(), sortByMinX);
    std::sort(summary.portals.begin(), summary.portals.end(), sortByMinX);
    std::sort(summary.interactives.begin(), summary.interactives.end(), sortByMinX);

    applyModifierBlocks(summary);
    estimateDuration(summary);

    summary.status = AnalysisStatus::Ok;
    summary.statusMessage = "Parsed and classified level objects.";
    return summary;
}

void LevelParser::parseHeaderTokens(std::string_view headerSegment, LevelMetadata& outMeta) {
    size_t pos = 0;
    while (pos < headerSegment.size()) {
        size_t c1 = headerSegment.find(',', pos);
        if (c1 == std::string_view::npos) break;
        std::string_view key = headerSegment.substr(pos, c1 - pos);

        size_t c2 = headerSegment.find(',', c1 + 1);
        std::string_view val = (c2 == std::string_view::npos)
            ? headerSegment.substr(c1 + 1)
            : headerSegment.substr(c1 + 1, c2 - (c1 + 1));

        int32_t intVal = 0;
        double doubleVal = 0.0;
        if (key == "kA13") {
            if (parseDouble(val, doubleVal)) {
                outMeta.songOffsetSec = doubleVal;
            }
        } else if (parseInt(val, intVal)) {
            if (key == "kA2") {
                outMeta.startingGamemode = mapHeaderGamemode(intVal);
            } else if (key == "kA3") {
                outMeta.startsMini = (intVal == 1);
            } else if (key == "kA4") {
                outMeta.startingSpeed = mapHeaderSpeed(intVal);
            } else if (key == "kA8") {
                outMeta.startsDual = (intVal == 1);
            } else if (key == "kA10") {
                outMeta.startsTwoPlayer = (intVal == 1);
            } else if (key == "kA11") {
                outMeta.startsFlippedGravity = (intVal == 1);
            } else if (key == "kA22") {
                outMeta.isPlatformer = (intVal == 1);
            }
        }

        if (c2 == std::string_view::npos) break;
        pos = c2 + 1;
    }
}

void LevelParser::parseObjectTokens(
    std::string_view objectSegment,
    uint32_t objectIndex,
    HitboarderSummary& outSummary
) {
    int32_t id = 0;
    double x = 0.0;
    double y = 0.0;
    double scale = 1.0;
    double rotation = 0.0;
    bool flipX = false;
    bool flipY = false;
    int32_t groupId = 0;
    int32_t targetGroupId = 0;
    int32_t linkId = 0;
    bool isNoTouch = false;
    bool isPassable = false;
    bool isHighDetail = false;
    double triggerDurationSec = 0.0;
    double triggerAlpha = 1.0;
    double moveDx = 0.0;
    double moveDy = 0.0;
    bool toggleActivate = true;
    bool hasToggleKey = false;

    size_t pos = 0;
    while (pos < objectSegment.size()) {
        size_t c1 = objectSegment.find(',', pos);
        if (c1 == std::string_view::npos) break;
        std::string_view keyStr = objectSegment.substr(pos, c1 - pos);

        size_t c2 = objectSegment.find(',', c1 + 1);
        std::string_view valStr = (c2 == std::string_view::npos)
            ? objectSegment.substr(c1 + 1)
            : objectSegment.substr(c1 + 1, c2 - (c1 + 1));

        int32_t key = 0;
        if (parseInt(keyStr, key)) {
            switch (key) {
                case 1:   parseInt(valStr, id); break;
                case 2:   parseDouble(valStr, x); break;
                case 3:   parseDouble(valStr, y); break;
                case 4: {
                    int32_t flag = 0;
                    if (parseInt(valStr, flag)) flipX = (flag == 1);
                    break;
                }
                case 5: {
                    int32_t flag = 0;
                    if (parseInt(valStr, flag)) flipY = (flag == 1);
                    break;
                }
                case 6:   parseDouble(valStr, rotation); break;
                case 10:  parseDouble(valStr, triggerDurationSec); break;
                case 28:  parseDouble(valStr, moveDx); break;
                case 29:  parseDouble(valStr, moveDy); break;
                case 32:  parseDouble(valStr, scale); break;
                case 35:  parseDouble(valStr, triggerAlpha); break;
                case 51:  parseInt(valStr, targetGroupId); break;
                case 56: {
                    int32_t flag = 0;
                    if (parseInt(valStr, flag)) {
                        toggleActivate = (flag == 1);
                        hasToggleKey = true;
                    }
                    break;
                }
                case 57: {
                    // Group IDs can be period-separated (e.g., "10.12.45"); take primary group
                    size_t dot = valStr.find('.');
                    parseInt(valStr.substr(0, dot), groupId);
                    break;
                }
                case 103: {
                    int32_t flag = 0;
                    if (parseInt(valStr, flag)) isHighDetail = (flag == 1);
                    break;
                }
                case 108: parseInt(valStr, linkId); break;
                case 121: {
                    int32_t flag = 0;
                    if (parseInt(valStr, flag)) isNoTouch = (flag == 1);
                    break;
                }
                case 134: {
                    int32_t flag = 0;
                    if (parseInt(valStr, flag)) isPassable = (flag == 1);
                    break;
                }
                default:
                    break;
            }
        }

        if (c2 == std::string_view::npos) break;
        pos = c2 + 1;
    }

    if (id <= 0) return;
    if (x > outSummary.metadata.maxObjectX) {
        outSummary.metadata.maxObjectX = x;
    }

    // In GD, Toggle trigger (1049) omits key 56 when "Activate Group" is unchecked (deactivate)
    if (id == 1049 && !hasToggleKey) {
        toggleActivate = false;
    }

    // Normalize GD flipY/flipX onto effective slope rotation so ceiling slopes map to 180/270
    double effectiveRotation = rotation;
    if (isSlopeId(id)) {
        int32_t rawRot = static_cast<int32_t>(std::round(rotation)) % 360;
        if (rawRot < 0) rawRot += 360;
        int32_t rot = 0;
        if (rawRot >= 45 && rawRot < 135) rot = 90;
        else if (rawRot >= 135 && rawRot < 225) rot = 180;
        else if (rawRot >= 225 && rawRot < 315) rot = 270;

        if (flipY) {
            if (rot == 0) rot = 270;
            else if (rot == 90) rot = 180;
            else if (rot == 180) rot = 90;
            else if (rot == 270) rot = 0;
        }
        if (flipX) {
            if (rot == 0) rot = 90;
            else if (rot == 90) rot = 0;
            else if (rot == 180) rot = 270;
            else if (rot == 270) rot = 180;
        }
        effectiveRotation = static_cast<double>(rot);
    }

    classifyObject(
        id, x, y, scale, effectiveRotation, groupId, targetGroupId, linkId,
        isNoTouch, isPassable, isHighDetail, triggerDurationSec, triggerAlpha,
        moveDx, moveDy, toggleActivate,
        objectIndex, outSummary
    );
}

void LevelParser::classifyObject(
    int32_t id,
    double x,
    double y,
    double scale,
    double rotationDeg,
    int32_t groupId,
    int32_t targetGroupId,
    int32_t linkId,
    bool isNoTouch,
    bool isPassable,
    bool /*isHighDetail*/,
    double triggerDurationSec,
    double triggerAlpha,
    double moveDx,
    double moveDy,
    bool toggleActivate,
    uint32_t objectIndex,
    HitboarderSummary& outSummary
) {
    const double s = (scale > 0.05) ? scale : 1.0;

    // 1. Check Portals & Screen-Wide Direction Triggers
    PortalKind portalKind = mapPortalId(id);
    if (portalKind != PortalKind::None) {
        AABB bounds{x - 15.0 * s, y - 45.0 * s, x + 15.0 * s, y + 45.0 * s};
        if (id == 2900 || id == 2901) {
            int32_t rot = static_cast<int32_t>(std::round(rotationDeg)) % 360;
            if (rot < 0) rot += 360;
            if (rot >= 45 && rot < 135) {
                portalKind = PortalKind::DirectionDown;
                bounds = AABB{x - 30.0, -500.0, x + 30.0, 20000.0};
            } else if (rot >= 225 && rot < 315) {
                portalKind = PortalKind::DirectionUp;
                bounds = AABB{x - 30.0, -500.0, x + 30.0, 20000.0};
            } else if (rot >= 135 && rot < 225) {
                portalKind = PortalKind::DirectionReverse;
                bounds = AABB{x - 30.0, -500.0, x + 30.0, 20000.0};
            } else {
                portalKind = PortalKind::DirectionRight;
                bounds = AABB{x - 450.0, y - 24.0, x + 450.0, y + 24.0};
            }
        }
        outSummary.portals.push_back(PortalObject{
            .objectIndex = objectIndex,
            .objectId = id,
            .kind = portalKind,
            .bounds = bounds,
            .linkId = linkId
        });
        return;
    }

    // 2. Check Interactive Objects (Orbs, Pads, Coins, Modifiers, Triggers)
    InteractiveKind interKind = mapInteractiveId(id);
    if (interKind != InteractiveKind::None) {
        if (interKind == InteractiveKind::SecretOrUserCoin) {
            outSummary.metadata.coinCount++;
        } else if (interKind == InteractiveKind::Trigger ||
                   interKind == InteractiveKind::MoveTrigger ||
                   interKind == InteractiveKind::ToggleTrigger) {
            outSummary.metadata.triggerCount++;
        }

        const double half = 18.0 * s;
        outSummary.interactives.push_back(InteractiveObject{
            .objectIndex = objectIndex,
            .objectId = id,
            .kind = interKind,
            .bounds = AABB{x - half, y - half, x + half, y + half},
            .targetGroupId = targetGroupId,
            .triggerDurationMs = static_cast<int32_t>(std::round(triggerDurationSec * 1000.0)),
            .triggerAlpha = triggerAlpha,
            .moveDx = moveDx,
            .moveDy = moveDy,
            .toggleActivate = toggleActivate
        });
        return;
    }

    // Objects marked "No Touch" (key 121) act purely as decoration
    if (isNoTouch) return;

    // 3. Red Borders (Lethal Hazards)
    if (isSpikeOrHazardId(id)) {
        // GD spike hitboxes are tighter than their visual 30x30 tile (~6x14 inner lethal core)
        double halfW = 3.5 * s;
        double halfH = 7.0 * s;

        // Saws / gears use radial square approximation (~60% of visual diameter)
        if (id == 88 || id == 89 || id == 98 || (id >= 183 && id <= 188) ||
            (id >= 397 && id <= 399) || (id >= 678 && id <= 680) ||
            (id >= 740 && id <= 742) || (id >= 1705 && id <= 1707)) {
            halfW = 18.0 * s;
            halfH = 18.0 * s;
        } else {
            // Adjust spike core dimensions when rotated 90 or 270 degrees
            int32_t rotNorm = static_cast<int32_t>(std::round(std::abs(rotationDeg))) % 180;
            if (rotNorm > 45 && rotNorm < 135) {
                std::swap(halfW, halfH);
            }
        }

        outSummary.borders.push_back(BorderBox{
            .objectIndex = objectIndex,
            .objectId = id,
            .kind = BorderKind::RedLethal,
            .bounds = AABB{x - halfW, y - halfH, x + halfW, y + halfH},
            .rotationDeg = rotationDeg,
            .groupId = groupId
        });
        return;
    }

    // 4. Blue Borders (Solids, Slabs, Slopes)
    if (isSlopeId(id)) {
        const double half = 15.0 * s;
        outSummary.borders.push_back(BorderBox{
            .objectIndex = objectIndex,
            .objectId = id,
            .kind = BorderKind::BlueSlope,
            .bounds = AABB{x - half, y - half, x + half, y + half},
            .rotationDeg = rotationDeg,
            .groupId = groupId
        });
        return;
    }

    if (isSlabOrPlatformId(id)) {
        const double halfW = 15.0 * s;
        const double halfH = 7.5 * s;
        outSummary.borders.push_back(BorderBox{
            .objectIndex = objectIndex,
            .objectId = id,
            .kind = BorderKind::BluePassablePlatform,
            .bounds = AABB{x - halfW, y + (15.0 * s - halfH * 2.0), x + halfW, y + 15.0 * s},
            .rotationDeg = rotationDeg,
            .groupId = groupId
        });
        return;
    }

    if (isStandardSolidBlockId(id)) {
        const double half = 15.0 * s;
        outSummary.borders.push_back(BorderBox{
            .objectIndex = objectIndex,
            .objectId = id,
            .kind = isPassable ? BorderKind::BluePassablePlatform : BorderKind::BlueSolid,
            .bounds = AABB{x - half, y - half, x + half, y + half},
            .rotationDeg = rotationDeg,
            .groupId = groupId
        });
    }
}

void LevelParser::applyModifierBlocks(HitboarderSummary& summary) {
    // Upgrade overlapping BlueSolid blocks to BlueHBlockSolid / BlueDBlockSolid
    std::vector<AABB> hBlocks;
    std::vector<AABB> dBlocks;
    std::unordered_set<int32_t> alphaZeroGroups;

    for (const auto& inter : summary.interactives) {
        if (inter.kind == InteractiveKind::HBlockModifier) {
            hBlocks.push_back(inter.bounds);
        } else if (inter.kind == InteractiveKind::DBlockModifier) {
            dBlocks.push_back(inter.bounds);
        } else if ((inter.kind == InteractiveKind::Trigger ||
                    inter.kind == InteractiveKind::MoveTrigger ||
                    inter.kind == InteractiveKind::ToggleTrigger) &&
                   inter.targetGroupId > 0 &&
                   inter.triggerAlpha <= 0.05) {
            alphaZeroGroups.insert(inter.targetGroupId);
        }
    }

    for (auto& border : summary.borders) {
        if (border.groupId > 0 && alphaZeroGroups.contains(border.groupId)) {
            border.isInvisibleOrAlphaZero = true;
        }
        if (border.kind == BorderKind::BlueSolid) {
            for (const auto& db : dBlocks) {
                if (border.bounds.intersects(db)) {
                    border.kind = BorderKind::BlueDBlockSolid;
                    break;
                }
            }
        }
        if (border.kind == BorderKind::BlueSolid) {
            for (const auto& hb : hBlocks) {
                if (border.bounds.intersects(hb)) {
                    border.kind = BorderKind::BlueHBlockSolid;
                    break;
                }
            }
        }
    }
}

void LevelParser::estimateDuration(HitboarderSummary& summary) {
    // Integrate playable duration across speed portal X-segments
    double currentX = 0.0;
    SpeedTier currentSpeed = summary.metadata.startingSpeed;
    double totalSec = 0.0;

    for (const auto& portal : summary.portals) {
        SpeedTier nextSpeed = currentSpeed;
        switch (portal.kind) {
            case PortalKind::Speed0_5x: nextSpeed = SpeedTier::Slow0_5x; break;
            case PortalKind::Speed1x:   nextSpeed = SpeedTier::Normal1x; break;
            case PortalKind::Speed2x:   nextSpeed = SpeedTier::Fast2x; break;
            case PortalKind::Speed3x:   nextSpeed = SpeedTier::Faster3x; break;
            case PortalKind::Speed4x:   nextSpeed = SpeedTier::Fastest4x; break;
            default: continue;
        }

        const double portalX = portal.bounds.centerX();
        if (portalX > currentX) {
            totalSec += (portalX - currentX) / speedUnitsPerSec(currentSpeed);
            currentX = portalX;
        }
        currentSpeed = nextSpeed;
    }

    // Add trailing distance to the end trigger/last object + ~1.5s end-wall buffer
    const double endX = summary.metadata.maxObjectX + (10.0 * kUnitsPerBlock);
    if (endX > currentX) {
        totalSec += (endX - currentX) / speedUnitsPerSec(currentSpeed);
    }

    summary.metadata.estimatedDurationSec = totalSec;
}

} // namespace geodan::hitboarder
