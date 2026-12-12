# iArtie GD-2.2081 Decompile Review

Status: **in progress**. Full-coverage audit of every file in the repository, reviewed in directory order and in batches.

- Repository: https://github.com/iArtie/gd-2.2081-decompiled (branch `main`)
- Commit audited: `d08ca95`
- Access: shallow clone with `GIT_LFS_SKIP_SMUDGE=1`. Git LFS objects were not fetched.
- Brief: inspect every file, document its classes, members and methods, and record decompilation and integrity issues.

This document is the working record. Each batch is appended as it is completed, with a progress tracker at the end.

---

## Phase 1: Manifest

Total files **N = 1,219**: 3 at the root and 1,216 under `src/`.

| Directory | Files |
|---|---|
| (root) | 3 |
| src/Audio | 14 |
| src/Cells | 46 |
| src/Cocos | 58 |
| src/Delegates | 142 |
| src/Editor | 66 |
| src/Layers | 258 |
| src/Managers | 32 |
| src/Models | 56 |
| src/Nodes | 20 |
| src/Objects | 130 |
| src/Pages | 28 |
| src/Platform | 25 |
| src/Popups | 238 |
| src/Sprites | 30 |
| src/UI | 38 |
| src/Utils | 35 |

The README's claim of 608 `.h` and 608 `.cpp` files under `src/` checks out.

---

## Progress

**[45 / 1219 files audited]**

Complete: the three root files, plus `src/Audio/FMODAudioState` (.h/.cpp), `src/Audio/FMODLevelVisualizer` (.h/.cpp), `src/Audio/AudioAssetsBrowser` (.h/.cpp) and `src/Audio/GJSongBrowser` (.h/.cpp), `src/Audio/MusicBrowser` (.h/.cpp) and `src/Audio/SFXBrowser` (.h/.cpp).

Headers read, `.cpp` pending (not counted yet): `FMODAudioEngine.h`.

Completed directories: none yet. The root is complete.

---

## Cross-file issues

These affect more than one file and are listed here once.

1. **`BoomListType` is defined twice, with different values.** `src/Utils/GJEnums.h:708` has `enum class BoomListType` (for example `Level = 0x5`). `src/UI/CustomListView.h:6` has a plain `enum BoomListType` (`Level = 6`). Any file that includes both will fail with a redefinition error.
2. **`BoomListType::AudioAssets` and `BoomListType::SongBrowser` are not defined anywhere in `src/`.** `AudioAssetsBrowser.cpp` and `GJSongBrowser.cpp` both use them.
3. **The FMOD SDK is not in the repo.** `FMODAudioEngine.h` uses `FMOD::System`, `FMOD::Sound`, `FMOD::Channel`, `FMOD::DSP`, `FMOD::ChannelGroup` and `FMOD_OPENSTATE`. No `fmod.hpp` or equivalent header exists.
4. **Referenced headers that do not exist:**
   - `FMODSoundState.h`, `FMODQueuedMusic.h`, `FMODSoundTween.h`: included by `FMODAudioState.h`.
   - `FMODSound.h`, `FMODMusic.h`, `FMODQueuedEffect.h`: included by `FMODAudioEngine.h` with no directory prefix. The README says includes are relative to `src/`, so these would need `Audio/` or another prefix even if they existed.
5. **`FLAlertLayer` API mismatch.** `src/Layers/FLAlertLayer.h` declares only one `create` overload, `create(const char*, const std::string*, const char*)`, and no `init`. Call sites use:
   - `FLAlertLayer::init(this, 150.0f)` in `AudioAssetsBrowser::init`, which is not declared.
   - A 10-argument `create` in `AudioAssetsBrowser::onInfo`.
   - A 6-argument `create` in `GJSongBrowser::onDeleteAll`.
6. **`CCMenuItemSpriteExtra::create` overload mismatch.** The header declares only `create(normal, selected, target, selector)`. `GJSongBrowser.cpp` calls the three-argument form `create(sprite, this, selector)` at lines 36, 45 and 53.
7. **Missing base classes.** `AudioAssetsBrowser.h` has no base class, but its `.cpp` relies on `FLAlertLayer` behaviour and passes `this` to `addMusicDownloadDelegate`. `MusicBrowser.h` names `FLAlertLayer`, `FLAlertLayerProtocol`, `MusicDownloadDelegate`, `SetTextPopupDelegate` and `SliderDelegate` as bases, but includes none of them.
8. **Member shadowing.** `FLAlertLayer` and `GJDropDownLayer` both declare `cocos2d::CCLayer* m_mainLayer`. `AudioAssetsBrowser.h` and `SFXBrowser.h` redeclare it. `FLAlertLayer` also declares `FLAlertLayerProtocol* m_alertProtocol`, while `AudioAssetsBrowser.h` declares `int m_alertProtocol`.

9. **`FMODAudioEngine` is called with the wrong arguments.** `MusicBrowser.cpp` calls `stopMusic()`, `isMusicPlaying()`, `getMusicLengthMS()`, `getMusicTimeMS()` and `setMusicTimeMS(time, true)`. The header requires `int` IDs or channels on the first four, and three arguments for `setMusicTimeMS`.
10. **Other signature mismatches, all compile errors:**
    - `ButtonSprite::create` is called with five arguments in `MusicBrowser.cpp` (lines 131 and 143). The header declares only `create(const char*)`.
    - `Slider::create` is called with three arguments in `MusicBrowser.cpp` (line 418). The header declares two.
    - `SliderThumb::getValue` is called as a static function in `MusicBrowser.cpp`. The header declares it as a non-static member.
    - `LoadingCircleSprite::create` is called with no argument in `SFXBrowser.cpp` (line 57). The header requires a `float`.
    - `LoadingCircleSprite::hideCircle` is called as a static function in `SFXBrowser.cpp` (lines 78 and 256). The header declares it as a non-static member.
    - `MusicSearchResult::updateObjects` is called with no argument in `MusicBrowser.cpp` (lines 234 and 321). The header requires an `AudioSortType`.
11. **Include paths that do not exist in the repo:** `CCScale9Sprite.h` (`MusicBrowser.cpp`) and `CCLabelBMFont.h` (`SFXBrowser.cpp`).
12. **Receiver passed as the first argument (decompiler pattern, applies to issues 5, 9 and 10).** Several call sites pass the object as an explicit first argument: `LoadingCircleSprite::hideCircle(m_circleSprite)`, `SliderThumb::getValue(...)`, and `GameManager::getGameVariable(gameManager, "…")`. A decompiler shows an implicit `this` this way. Issues 5, 9 and 10 call these compile errors, and as reconstructed they are. The likely cause is the decompiler, though, not a bug in the shipped game, so treat them as reconstruction work. Fix them as instance calls on the receiver object. Repo-wide, `GameManager::getGameVariable` is called this way at 14 sites in 7 files: `ShareLevelSettingsLayer.cpp:144`, `ShareLevelLayer.cpp:129`, `PlayLayer.cpp:2236, 2912, 2974, 2978, 3022, 3031`, `ShaderLayer.cpp:1177`, `AppDelegate.cpp:188`, `FMODAudioEngine.cpp:76, 90`, and `CreateParticlePopup.cpp:646–647`. The declaration is `bool getGameVariable(const char* key);` (instance). The usual form, `GameManager::sharedState()->getGameVariable(…)`, appears in 30 files.
13. **`IconType` is defined twice with different enumerator names.** `Utils/GJEnums.h:954` uses `Ufo`, and `Models/GJUserScore.h:6` uses `UFO`. Any file that includes both headers fails to compile, and any use of `IconType::Ufo` depends on which header it sees. `CommentCell.cpp:152` uses `Ufo`.
14. **Derived cell classes redeclare base-class members.** `TableViewCell` owns `m_width`, `m_height`, `m_backgroundLayer`, `m_mainLayer` and `m_tableView`, and its constructor sets them. The reconstructed headers of `AchievementCell`, `ArtistCell` and `CommentCell` declare private copies of the first four, which hide the base members. `CustomMusicCell` declares copies of `m_songInfoObject` and `m_selected`, which hide the ones in `CustomSongCell`. `GJLevelScoreCell`, `GJLocalLevelScoreCell`, `GJMessageCell` and `GJRequestCell` redeclare the four `TableViewCell` members in the same way. Where a derived copy is never assigned, its uses read null or zero. The fix is to remove the redeclarations.
15. **Repo symbols used by the cell classes that no repo header declares:** `GameLevelManager.h` (the file itself is absent from `src`), with `sharedState`, `userNameForUserID`, `tryGetUsername`, `getSavedLevel`, `getSavedDailyLevelFromLevelID`, `deleteAccountComment`, `deleteLevelComment` and `hasLikedItemFullCheck`; `GameToolbox::split`; `GJItemIcon::create` (only `createBrowserItem` is declared); `TextArea::colorAllCharactersTo`; and most of the `GJComment` fields that `CommentCell` uses (see that section).
16. **Call-site arity and type mismatches:**
    - `ButtonSprite::create` is declared with one argument (`caption`). Calls with 4 arguments appear at `CommentCell.cpp:315` and `:336`, and a 10-argument call at `ArtistCell.cpp:56`. (This matches issue 10.)
    - `TextArea::create` takes an `int` as its last argument. `CommentCell.cpp:281` passes a `CCPoint`, and `AchievementCell.cpp:169` passes `false`.
    - `FLAlertLayer::create` is declared as `(const char* title, const std::string* desc, const char* btn)`. `CommentCell.cpp:453` passes `this` as its first argument.
17. **Virtual-dispatch mismatches.** `LikeItemDelegate::likedItem` is not virtual (`Delegates/LikeItemDelegate.h:7`), yet `CommentCell` marks its version `virtual … override`. `CustomSongCell::loadFromObject` is not virtual (`CustomSongCell.h:15`), yet `CustomMusicCell` marks its version `override`. See the `CommentCell` section for the runtime effect of the first.
18. **Delegate headers are broken or incomplete.**
    - `Delegates/CustomSFXDelegate.h` (16 lines) contains method definitions (`int CustomSFXDelegate::getActiveSFXID()`, `overridePlaySFX`, `sfxObjectSelected`), no class declaration, and a self-include with no include guard. Its content looks like the `.cpp`. `Delegates/CustomSFXDelegate.cpp` also exists. The `Delegates` batch will check both.
    - `Delegates/CustomSongDelegate.h` declares `getActiveSongID` and `songIDChanged` without `virtual`. It does not declare `getLevelSettings` or `getSongFileName`, which `CustomSongCell` marks `override`.
    - `Delegates/TableViewCellDelegate.h` declares `getCellDelegateType`, `getSelectedCellIdx` and `shouldSnapToSelected` as virtual. It does not declare `cellPerformedAction`, which `CustomSFXCell.cpp:67` and `CustomSongCell.cpp:117` call.
19. **`updateBGColor` is marked `override` in three cell classes.** `CustomSFXCell.h:16`, `CustomSongCell.h:17` and `CustomMusicCell.h:14` all use it. No base in the repo (`TableViewCell`, `CCLayer`, or any delegate header) declares `updateBGColor` as virtual. Other cells declare it without `override` (`AchievementCell.h:17`, `LevelCell.h:25`), so the keyword is probably the reconstruction error.
20. **`TableViewCell` declares no `init()`.** `Cells/TableViewCell.h` declares a constructor, `updateVisibility` and a destructor. Subclasses still call `TableViewCell::init()` (`AchievementCell.cpp:29`, `CustomSFXCell.cpp:20`, `CustomSongCell.cpp:22`), and two mark their own `init()` as `override` (`GJLevelScoreCell.h:13`, `GJLocalLevelScoreCell.h:12`). The fix is `virtual bool init();` on `TableViewCell`. `GJScoreCell.h:14`, `GJUserCell.h:15`, `GameCell.h:12` and `LevelCell.h:15` also declare `init() override`. A second base-class defect sits next to it: `TableViewCell.h:13` declares `~TableViewCell()` without `virtual`, so `LevelCell.h:17`'s `virtual ~LevelCell() override` does not compile. The base destructor needs to be virtual.
21. **Cells pass `this` as a callback target without inheriting the protocol.** The `FLAlertLayer::create` calls pass `this` as the target. `CommentCell` supports that by deriving `FLAlertLayerProtocol`. `GJMessageCell` and `GJRequestCell` do not derive it (`GJMessageCell.cpp:176`, `GJRequestCell.cpp:173`). `UploadActionPopup::create` takes an `UploadPopupDelegate*` as its first parameter (`UploadActionPopup.h:15`), and neither cell derives that type either (`GJMessageCell.cpp:138`, `GJRequestCell.cpp:134`). Each is a compile error. Add the protocols as bases. `GJScoreCell.h:11` declares `FLAlert_Clicked` without deriving `FLAlertLayerProtocol`, and `GJUserCell.h:12` does the same.
22. **Duplicate and undeclared enums.** Several enums are defined in more than one header, so any file that includes both fails to compile. Some referenced enums are not declared anywhere in the repo:
    - `LeaderboardStat`: `Models/GJUserScore.h:17`, `Utils/GJEnums.h:1113`, `Layers/LeaderboardsLayer.h:14`.
    - `SearchType`: `Utils/GJEnums.h:3`, `Models/GJSearchObject.h:5`.
    - `GJDifficultyName`: `Utils/GJEnums.h:571`, `Sprites/GJDifficultySprite.h:9`.
    - `GJLevelType`: `Utils/GJEnums.h:933`, `Models/GJGameLevel.h:10`.
    - `DemonDifficultyType`: `Utils/GJEnums.h:395`, `Models/GJGameLevel.h:16`.
    - `IconType` (issue 13) is another case of the same.
    - Referenced but not declared: `LevelType` (`LevelCell.cpp:54`, `:116`) and `DifficultySize` (`LevelCell.cpp:343`).
    Fix: one definition per enum, in `GJEnums.h`, and the other headers include it.

**Checked and correct:** `CustomListView::create(entries, type, height, width)` takes height before width. `AudioAssetsBrowser::setupList` passes `220, 340`, which is correct for that signature. This was flagged as a possible mismatch during review and then resolved.

---

## Per-file findings

### Root

**`.gitattributes`**
- Only `* text=auto` is active, which normalizes line endings.
- Everything else is commented-out template text: merge drivers, binary image entries and diff drivers.
- No decompilation-specific content.

**`.gitignore`**
- The standard Visual Studio template from github/gitignore.
- No tracked file is matched by an ignore rule (`git ls-files -ci --exclude-standard` returns zero).

**`README.md`**
- The file count is accurate (608 `.h` and 608 `.cpp` under `src/`).
- Claims the project has never been compiled. The findings below support that.
- The Platform description lists `std`, `cocos2d`, `fmt`, `pugi` and `llvm`. The directory also contains `_Global`, `_JNIEnv`, `__cxxabiv1`, `__gnu_cxx`, `internal`, `xml_string_writer` and `ThirdParty/`, so the list is incomplete.
- Line 97 has a stray `**` after "structure:".
- The `GJEnums.h` provenance note (taken from Geode bindings) is to be checked when `src/Utils` is reviewed.

### src/Audio/FMODAudioState (.h, .cpp): complete

**Identity.** `class FMODAudioState`, no base class. Holds per-channel and per-group audio state for the FMOD engine.

**Includes.** `FMODSoundState.h`, `FMODQueuedMusic.h`, `FMODSoundTween.h`. None exist in the repo (cross-file issue 4).

**Members** (all public, no defaults in the header):

| Member | Type |
|---|---|
| `m_elapsed` | `float` |
| `m_interval` | `float` |
| `m_unkUint64_1` | `unsigned long long`, purpose unknown |
| `m_soundStateForChannels` | `unordered_map<int, FMODSoundState>` |
| `m_queuedMusicForChannels1`, `m_queuedMusicForChannels2` | `unordered_map<int, FMODQueuedMusic>` |
| `m_volumeForEffectChannels`, `m_volumeModForEffectChannels`, `m_pitchForEffectChannels` | `unordered_map<int, float>` |
| `m_volumeForEffectGroups`, `m_volumeModForEffectGroups`, `m_pitchForEffectGroups` | `unordered_map<int, float>` |
| `m_volumeForMusicChannels`, `m_volumeModForMusicChannels`, `m_pitchForMusicChannels` | `unordered_map<int, float>` |
| `m_intervalForEffects` | `unordered_map<int, float>` |
| `m_tweensForEffectChannels`, `m_tweensForEffectGroups`, `m_tweensForMusicChannels` | `map<pair<int,int>, FMODSoundTween>` |

**Methods.**
- Constructor: sets `m_elapsed`, `m_interval` and `m_unkUint64_1` to 0.
- Destructor: clears all 16 containers. This matches the header exactly.

**Integrity.**
- Missing includes (cross-file issue 4).
- The destructor is redundant, since the containers are destroyed automatically. This looks like decompiler residue.
- `m_unkUint64_1` is never used.

### src/Audio/FMODLevelVisualizer (.h, .cpp): complete

**Identity.** `class FMODLevelVisualizer : public cocos2d::CCNode`. A three-bar volume meter with a peak marker.

**Header.**
- Public: `static create()`, `bool init()`, `updateVisualizer(float volume, float peak, float time)`, destructor.
- Private: `float m_width`.
- `init()` is not marked `override`. It still overrides `CCNode::init` because that method is virtual.

**`create()`.** Allocates with `new`, calls `init()`, then autoreleases on success. On failure it calls `delete`, which is correct because the object was never autoreleased.

**`init()`.**
- Sets the content size to 7×100.
- Loads `PixelSheet_01.png` from the texture cache and calls `setAliasTexParameters()`. **No null check.** A missing asset crashes here.
- Creates a sprite batch with capacity 5 (a starting capacity; cocos2d-x 2.x grows the atlas as needed) and tags it 50.
- Creates a base sprite, colour (55,55,55), scaled to 10 wide and 100 tall. **The Y scale divides by `width`, not `height`.** That is only correct if the sprite is square. The asset was not available to check.
- Sets `m_width = width` and `scale = 6 / width`.
- Builds three bars stacked from y = -48:
  - Bar 0: white, tag 100, range 0.0–0.6, opacity 100.
  - Bar 1: yellow (255,200,0), tag 200, range 0.6–0.85, opacity 255.
  - Bar 2: red, tag 300, range 0.85–1.0, opacity 255.
  - Each bar has two sprites, j = 0 and j = 1. The bars meet exactly, at y = 9.6 and y = 33.6, so the layout is consistent.
- **Compile error.** Line 97 calls `sprite->setTag(tag)` after the inner `for (j)` loop closes. `sprite` is declared inside that loop, so it is out of scope.
- `p.y += 0.0f` is a no-op. This is decompiler residue.
- Creates a peak sprite: colour (55,55,55), 1 px tall, tag 400, z-order 2.
- Calls `updateVisualizer(0, 0, 0)`.

**`updateVisualizer(volume, peak, time)`.**
- `batch = getChildByTag(50)` has no null check.
- For each bar, finds the tagged sprite. The bar is visible only when `volume > start`. It is clamped to `end`, and Y scale is set to `(clamped - start) * 96 / m_width`.
- Because of the tag issue above, only one sprite per bar is tagged. The translucent j = 0 layer therefore never changes after init. It may be intended as a fixed ghost bar, but the code does not show that.
- Peak: Y position is `peak * 96 - 48`. Colour is red above 0.85, yellow above 0.6, green otherwise.
- Opacity is `(int)((0.5 - time) * 255)`. **No upper clamp.** If `time < -0.5` the value exceeds 255 and wraps when cast to `GLubyte`. The `if (opacity > 0)` branch and its `else` produce the same result, so the branch is redundant.
- Visibility: `setVisible(peak > 0)`.

**Destructor.** Empty.

### src/Audio/AudioAssetsBrowser (.h, .cpp): complete

**Identity.** `class AudioAssetsBrowser`. The `.cpp` treats it as an `FLAlertLayer` popup. The header declares no base class (cross-file issue 7).

**Header methods.** `static create(vector<int>*, vector<int>*)`; `init(...)`; `getCellDelegateType()` and `getSelectedCellIdx()` (both `int`); `keyBackClicked()`; `musicActionFailed(int)`; `onClose`, `onInfo`, `onPage` (all take `CCObject*`); `registerWithTouchDispatcher()`; `setupList()`; `trySetupAudioBrowser()`; `updatePageLabel()`; a non-virtual destructor.

**Header members.**
- Pointers: `LoadingCircleSprite* m_loadingCircle`, `GJCommentListLayer* m_songList`, `CCArray* m_songInfoObjects`, `CCLayer* m_mainLayer`, `CCMenu* m_buttonMenu`, `CCLabelBMFont* m_pageIndicatorLabel`.
- Vectors: `m_songIds`, `m_sfxIds`.
- `bool m_noElasticity`.
- `int` flags: `m_joystickConnected`, `m_controlConnected`, `m_alertProtocol`, `m_scene`, `m_reverseKeyBack`, `m_ZOrder`, `m_button1`, `m_button2`, `m_scrollingLayer`, `m_containsBorder`, `m_noAction`, `m_forcePrioRegistered`.

**`.cpp` behaviour.**
- `create()`: `new`, `init`, autorelease on success, `CC_SAFE_DELETE` on failure. Correct.
- `init()`:
  - Calls `FLAlertLayer::init(this, 150)` (cross-file issue 5).
  - Sets `m_noElasticity`, copies both ID vectors.
  - Builds a background (scale-9 sprite, 440×290), a title ("Audio Assets", `bigFont.fnt`), a close button and an info button (both `CCMenuItemSpriteExtra`, 4-argument form, which matches the header).
  - Creates a page label, a loading circle, and registers as a `MusicDownloadManager` delegate. Then calls `setupList()`.
  - Uses `m_mainLayer` throughout, but never assigns it. It relies on the missing base class, since `FLAlertLayer` declares `m_mainLayer`.
  - Sets `m_joystickConnected = -1`.
- `keyBackClicked()` → `onClose(nullptr)`.
- `onClose()`: disables keypad, removes itself with cleanup. The object is not released explicitly.
- `onInfo()`: builds a message of downloaded and missing song and SFX IDs, using `<cg>` and `<cr>` colour tags. Shows an `FLAlertLayer` with 10 arguments (cross-file issue 5).
- `onPage()`: **empty**.
- `registerWithTouchDispatcher()`: targeted delegate at priority -500, swallowing touches.
- `setupList()`:
  - Releases the old `m_songInfoObjects`, unregisters and removes the old list.
  - Builds a new array from `getSongInfoObject` and retains it.
  - Creates a `CustomListView` (220 high, 340 wide) and a `GJCommentListLayer` around it, then calls `updatePageLabel()`.
  - The `BoomListType::AudioAssets` enumerator does not exist (cross-file issue 2).
- `trySetupAudioBrowser()`: when `m_sfxObjects` exists it calls `getCustomContentURL()` and then `setupList()` at once. The other branches start asynchronous work. The intended sequencing is unclear.
- `updatePageLabel()`: **empty**. The page label is never updated.
- `musicActionFailed()`: hides the loading circle only.
- `getCellDelegateType()` returns constant 1. `getSelectedCellIdx()` returns constant 0. Both look like stubs.
- Destructor: **empty.** `m_songInfoObjects` is retained in `setupList()` and never released, so it leaks when the browser is destroyed.

**Integrity.**
- Base class missing (issue 7); `FLAlertLayer` API mismatch (issue 5); `BoomListType` enumerators missing (issue 2).
- `m_mainLayer` redeclared in the header, shadowing the base (issue 8).
- `m_alertProtocol` declared `int` here, but `FLAlertLayer` has `FLAlertLayerProtocol*` with the same name (issue 8).
- Flags typed `int` whose names suggest `bool` (`m_joystickConnected`, `m_containsBorder`, `m_noAction`, `m_forcePrioRegistered`), following the README's `DWORD` rule. `m_noElasticity` is `bool`, so the typing is inconsistent.
- Unknown purpose: `m_scene`, `m_ZOrder`, `m_button1`, `m_button2`, `m_scrollingLayer`, `m_reverseKeyBack`, `m_controlConnected`.

### src/Audio/GJSongBrowser (.h, .cpp): complete

**Identity.** `class GJSongBrowser : public GJDropDownLayer`. A paged list of downloaded songs.

**Header.**
- Methods: `static create()`, `init() override`, `customSetup() override`, `exitLayer`, `onDeleteAll`, `onNextPage`, `onPrevPage` (all `CCObject*`), `loadPage(int)`, `setupPageInfo(int, int, int)`, `setupSongBrowser(CCArray*)`, `FLAlert_Clicked(FLAlertLayer*, bool)`, `getSelectedCellIdx()`, a virtual destructor.
- Members: `int m_songID`, `int m_page`, `CCMenuItemSpriteExtra* m_leftArrow`, `m_rightArrow`, `CCLayer* m_mainLayer`, `CCLabelBMFont* m_countText`, `CCArray* m_downloadedSongs`, `GJListLayer* m_listLayer`, `CustomListView* m_listView`.
- **`GJDropDownLayer` is not included or forward-declared.** The file exists at `src/Layers/GJDropDownLayer.h`, but this header never references it, so the header does not compile on its own.

**`.cpp` behaviour.**
- `create()`: `new`, `init`, autorelease; `delete` on failure. Correct.
- `init()`: calls `GJDropDownLayer::init("Downloaded Songs")`, then `loadPage(0)`. This relies on the base calling `customSetup()` before it returns (verify when `GJDropDownLayer.cpp` is reviewed).
- `customSetup()`:
  - Creates left and right arrows and a delete button. Uses the three-argument `CCMenuItemSpriteExtra::create` (cross-file issue 6, compile error).
  - Creates the count label and fetches the downloaded songs (retained).
  - **Dereferences `m_listLayer`, which is never assigned anywhere in this file** and is not declared by `GJDropDownLayer.h`. Runtime null dereference.
- `loadPage(page)`:
  - Sets `m_page`, hides the left arrow on page 0.
  - Filters `m_downloadedSongs` to songs still downloaded, and **retains the new array without releasing the previous one**. Each page change leaks one retain.
  - Builds a 10-item page, shows or hides the right arrow, then calls `setupPageInfo` and `setupSongBrowser`.
- `setupPageInfo(itemCount, pageStartIdx, pageEndIdx)`:
  - The third parameter is a page size (callers pass 10), not an end index. The name `pageEndIdx` is misleading.
  - Repeats the left-arrow visibility logic from `loadPage`.
  - With zero items it shows "1 to 0 of 0". Cosmetic.
- `setupSongBrowser(songs)`: removes the old list by tag 9, creates a new `CustomListView` (220 high, 356 wide), and adds it to `m_listLayer` (null, see above). `BoomListType::SongBrowser` does not exist (issue 2).
- `FLAlert_Clicked(layer, btn2)`:
  - If the tag is 1 and the second button was pressed, deletes every downloaded song, clears unused songs, and exits.
  - Iterates by index. If `getDownloadedSongs()` returns a live array, deleting while iterating can skip entries. This needs checking in `MusicDownloadManager.cpp`.
- `onDeleteAll()`: shows a confirmation alert with tag 1. Uses a six-argument `FLAlertLayer::create` (issue 5).
- `onNextPage()` and `onPrevPage()`: call `loadPage` with `page ± 1`. No bounds checks, though the arrows hide the invalid directions.
- `exitLayer()`: calls `FMODAudioEngine::sharedEngine()->stopAllMusic(true)`. **`FMODAudioEngine.h` is not included**, and neither `GJSongBrowser.h`, `GJDropDownLayer.h` nor `FLAlertLayer.h` includes it. Compile error. Behaviour note: this stops all music, not only music this browser started.
- `getSelectedCellIdx()`: returns constant 0.
- Destructor: releases `m_downloadedSongs`. Correct for the final array, but earlier arrays leak (see `loadPage`).

### src/Audio/MusicBrowser (.h, .cpp): complete

- Bases: `FLAlertLayer`, `FLAlertLayerProtocol`, `MusicDownloadDelegate`, `SetTextPopupDelegate`, `SliderDelegate`. **None of the headers are included** (issue 7). `FLAlertLayer` appears only as a forward declaration, which is not enough to use it as a base.
- Forward declarations: `FLAlertLayer`, `GJCommentListLayer`, `MusicBrowserDelegate`, `MusicSearchResult`, `Slider`, `LoadingCircleSprite`, `CCMenuItemSpriteExtra`, `SetTextPopup`.
- Methods: `static create(int, GJSongType)`, `init(int, GJSongType)`, `keyBackClicked() override`, `registerWithTouchDispatcher() override`, `update(float) override`, `FLAlert_Clicked`, `getSelectedCellIdx()`, `musicActionFailed(GJMusicAction)`, `musicActionFinished(GJMusicAction)`, `onArtistFilters`, `onClearSearch`, `onClose`, `onPage`, `onPlaybackControl`, `onSearch`, `onTagFilters`, `onUpdateLibrary`, `setTextPopupClosed(SetTextPopup*, std::string)`, `setupList(MusicSearchResult*)`, `setupMusicBrowser()`, `setupSongControls()`, `sliderChanged(CCObject*)`, `sliderEnded(Slider*)`, `trySetupMusicBrowser()`, `updatePageLabel()`, and a virtual destructor.
- Members are **protected**, unlike the other headers in this directory. Most have default initializers (`= nullptr`, `= 0`, `= false`). That style is inconsistent with `AudioAssetsBrowser.h`.
- The enum types `GJMusicAction` and `GJSongType` come from `Utils/GJEnums.h`, which is included.

**`.cpp` behaviour.**
- `create()`: `new`, `init`, autorelease on success, `delete` on failure. Correct.
- `init(songID, songType)`:
  - Builds a background, info label, close button, previous and next page buttons (tags 0 and 1), a refresh button (hidden until a list exists), a search button, a clear-search button (hidden), tag and artist filter buttons, a page label, a type badge for NCS and Chompo, and a loading circle.
  - Calls `setupSongControls()`, registers as a `MusicDownloadManager` delegate, parses the library if none is loaded, then `trySetupMusicBrowser()`.
  - Calls `scheduleUpdate()`, so `update()` runs every frame.
  - Relies on `FLAlertLayer` for `m_mainLayer` and `m_buttonMenu`, which the base declares (verified).
- `FLAlert_Clicked`: resets to page 0 and rebuilds the list for tag 0 or 1. Dereferences `m_searchResult` without a null check.
- `musicActionFailed`: hides the loading circle with no null check (`SFXBrowser` does check). For the library-update action it shows a toast when not auto-updating.
- `musicActionFinished`: starts a library update when a download finished and `m_gettingURL` is set. Otherwise it calls `trySetupMusicBrowser()`.
- `onArtistFilters` and `onTagFilters`: open an `OptionsScrollLayer` with the matching filter array. Their arguments match the declared `create(objects, recreate, minimum)`. Sets `m_alertProtocol = this`.
- `onClearSearch` and `setTextPopupClosed`: reset the query and page, then call `updateObjects()`, which is a signature mismatch (issue 10).
- `onClose`: unregisters and removes the list, notifies the delegate, disables the keypad and removes the layer.
- `onPage`: **off by one.** The maximum page is `ceil(total / 10)`, but valid indices run from 0 to `ceil(total / 10) - 1`. The next button can move to one empty trailing page. `setupList` uses `ceil((total - 1) / 10)`, which is correct, so the two disagree.
- `onPlaybackControl`: stops music when the stop button (tag 0) is pressed. Calls `stopMusic()` with no argument (issue 9).
- `onSearch`: `SetTextPopup::create` with seven arguments, which matches its declaration.
- `onUpdateLibrary`: `m_autoUpdating` is true when `sender` is null. Calls `tryUpdateMusicLibrary()` or `getCustomContentURL()`, depending on whether the URL is known.
- `setTextPopupClosed`: see `onClearSearch`.
- `setupList(musicSearchResult)`:
  - Shows a version toast if the library version changed.
  - Updates the info label and hides the spinner.
  - Removes the old list, then retains the new search result and releases the old one. The order is correct, including when the same object is passed.
  - Builds the visible page (10 items, `startIdx` to `startIdx + 9`, inclusive). Creates a `CustomListView` and a `GJCommentListLayer`. Shows the refresh button.
  - Computes `maxPage` correctly, sets arrow visibility, and updates the filter button backgrounds with `getNormalImage()` (not declared in the header, issue 10 scope; verify).
  - `updatePageLabel()`.
- `setupMusicBrowser()`: fetches the URL if needed, creates a `MusicSearchResult` for the song type, calls `updateObjects(sortType)`, sets up the list, and triggers an update if the library is not already downloading.
- `setupSongControls()`: creates a `Slider` (three arguments, issue 10), a time label, and a stop button (tag 0). Positions them relative to a base point.
- `sliderChanged`: calls `SliderThumb::getValue` as a static call (issue 10) and **discards the result**. It has no effect.
- `sliderEnded`: when music is playing, reads the thumb value, multiplies by the track length, and seeks. Calls `isMusicPlaying()`, `getMusicLengthMS()` and `setMusicTimeMS()` with the wrong arguments (issue 9).
- `trySetupMusicBrowser()`: sets up if the library is loaded. Otherwise downloads the library if a URL is known, or fetches the URL.
- `update(dt)`: while music plays, enables the slider and shows the time label, the time and length, and moves the slider. Otherwise hides the controls.
  - **Division by zero risk:** `timeMS / lengthMS` is not guarded. If music is playing and the length reports 0, the value becomes infinity or NaN.
- `updatePageLabel()`: shows "No matches" when empty, otherwise "start to end of count", with the same page size. Consistent with `setupList`.
- Destructor: **empty.** `m_searchResult` is retained in `setupList` and never released, so it leaks.

**Integrity.**
- Compile errors from the cross-file issues: `FLAlertLayer::init(150)` (issue 5), `ButtonSprite::create` (10), `Slider::create` (10), static `SliderThumb::getValue` (10), `updateObjects()` (10), `FMODAudioEngine` calls (9), `CCScale9Sprite.h` (11).
- `getNormalImage()` on `CCMenuItemSpriteExtra` is not declared in its header. It may come from a cocos2d base class, which needs verifying.
- Behaviour: `sliderChanged` discards its result (see above).

### src/Audio/SFXBrowser (.h, .cpp): complete

**`.cpp` behaviour.**
- `create(id)`: `new`, `init`, autorelease, `delete` on failure. Correct.
- `init(id)`:
  - Calls `FLAlertLayer::init(150)`, which is undeclared (issue 5).
  - Reads `GameManager::sharedState()->getGameVariable("0148")` for compact mode. This matches the declaration.
  - Creates `m_mainLayer` as a new `CCLayer` and adds it to the popup. **This assigns the `SFXBrowser` shadow member** (issue 8). The base `FLAlertLayer::m_mainLayer` stays null, so any base method that uses it sees null. `AudioAssetsBrowser` takes the other approach and relies on the base's `m_mainLayer`. The two popups use different conventions.
  - Creates a background, a button menu and a `LoadingCircleSprite::create()`, which is missing its required argument (issue 10). The loading circle is added to the popup, not `m_mainLayer`, which is inconsistent.
  - Calls `trySetupSFXBrowser()`.
- **The UI controls are never created.** `m_infoLabel`, `m_pageLabel`, `m_prevButton`, `m_nextButton`, `m_clearSearchButton`, `m_backButton`, `m_searchLabel`, `m_nameLabel`, `m_pathLabel` and `m_refreshButton` are declared in the header and used throughout the `.cpp`, but nothing in this file assigns them. The menu is created, but no buttons are added to it. **The first call to `setupList` writes to `m_infoLabel` and crashes**, because `init` leads straight into `setupSFXBrowser`, which calls `setupList`. Close, search, sort and paging are all unreachable through the UI as written.
- `musicActionFailed`: hides the loading circle with a static call (issue 10). Shows a toast when not auto-updating, with the same behaviour as `MusicBrowser`.
- `musicActionFinished`: same logic as `MusicBrowser`.
- `onClearSearch`: clears the query and page, then `updateObjects(m_sortType)`, which matches the declaration.
- `onClose`: notifies the delegate, disables the keypad and removes the layer.
- `onCredits`: opens a `URLViewLayer` with the SFX artists list and shows it.
- `onExitFolder`: moves to the parent folder, then recomputes the page for the selected item.
- `onPage`:
  - **Off by one.** `maxPage = (int)ceilf((float)(totalObjects / m_cellAmount))` divides as integers before `ceilf`, so the ceiling does nothing. With exact multiples it allows one empty trailing page. For example, 40 items at 20 per page allows index 2, which is empty. `updatePageLabel` uses `(total - 1) / cell`, which is correct.
  - Paging before the first page calls `onExitFolder`. This looks intended.
- `onSearch`: `SearchSFXPopup::create(query)` matches its declaration. Sets `m_delegate` (type not verified).
- `onSorting`: `SelectSFXSortLayer::create(m_sortType)` and `layer->m_delegate = this`. Not verified against the declarations.
- `onToggleCompactMode`: toggles the compact-mode variable, sets the page size, resets to page 0 and rebuilds. Signatures match.
- `onUpdateLibrary`: same logic as `MusicBrowser`, using `tryUpdateSFXLibrary()`.
- `registerWithTouchDispatcher`: targeted delegate at priority -500, swallowing touches.
- `setTextPopupClosed`: same logic as `onClearSearch`.
- `setupList(searchResult)`:
  - Shows a version toast when the library version changed. Formats the info text and sets it on `m_infoLabel`, which is never created (see above).
  - Hides the loading circle with a static call (issue 10).
  - Releases the old SFX array and the old list, then retains the new search result and releases the old one. The order is correct.
  - Sets visibility for the clear-search and back buttons, then the search and name labels, which are also never created.
  - Builds the visible page with `startIdx = startIndex * cellAmount` and an exclusive `endIdx`. Correct.
  - Creates a `CustomListView` and a `GJCommentListLayer` around the array, positions the list, shows the refresh button and calls `updatePageLabel()`.
- `setupSFXBrowser()`: fetches the URL if needed, creates a search result, selects the folder (falling back to folder 1), sets the page from the selected SFX ID, then runs `setupList` with snap-to-selected on. Triggers a library update if not yet downloaded.
- `shouldSnapToSelected()`: returns the flag.
- `sortSelectClosed`: applies the chosen sort, resets to page 0, rebuilds. Reads `layer->m_sortType` (not verified).
- `trySetupSFXBrowser()`: same logic as `MusicBrowser`, using the SFX library.
- `updatePageLabel()`: correct page arithmetic. When empty, shows "No matches" and hides both arrows. Also writes to `m_pageLabel`, `m_prevButton` and `m_nextButton`, which are never created (see above).
- Destructor: **empty.** `m_searchResult` and `m_sfxObjects` are retained and never released, so they leak.

**Integrity.**
- `#include "CCLabelBMFont.h"` (issue 11).
- Compile errors from the cross-file issues: `FLAlertLayer::init(150)` (issue 5), `LoadingCircleSprite::create()` (10), static `hideCircle` calls (10).
- Shadowing of `m_mainLayer` (issue 8).
- Missing construction of ten UI members, which is a runtime crash in the first list build.

### src/Audio/SFXBrowser (.h, .cpp): complete (header section below, `.cpp` section after the header)

- Bases: `FLAlertLayer`, `SetTextPopupDelegate`, `SelectSFXSortDelegate`, `MusicDownloadDelegate`. All four headers are included, which is correct.
- `SetTextPopup` is used as a parameter type, but `SetTextPopupDelegate.h` does not forward-declare it. It compiles only if another header is included first.
- `SelectSFXSortLayer` is forward-declared by `SelectSFXSortDelegate.h`, so that use is fine.
- **Redeclares `cocos2d::CCLayer* m_mainLayer`**, which shadows the `FLAlertLayer` member (issue 8).
- Methods: `static create(int)`, `init(int)`, `getSelectedCellIdx()`, `keyBackClicked() override`, `musicActionFailed(GJMusicAction) override`, `musicActionFinished(GJMusicAction) override`, `onClearSearch`, `onClose`, `onCredits`, `onExitFolder`, `onPage`, `onSearch`, `onSorting`, `onToggleCompactMode`, `onUpdateLibrary`, `registerWithTouchDispatcher() override`, `setTextPopupClosed(...) override`, `setupList(SFXSearchResult*)`, `setupSFXBrowser()`, `shouldSnapToSelected()`, `sortSelectClosed(SelectSFXSortLayer*) override`, `trySetupSFXBrowser()`, `updatePageLabel()`, and a destructor. The destructor is not declared `virtual`, but it is implicitly virtual through `CCNode`.
- Members (protected): `int m_sfxID`, `bool m_snapToSelected`, `SFXBrowserDelegate* m_delegate`, `bool m_autoUpdating`, `bool m_gettingURL`, `LoadingCircleSprite* m_circleSprite`, `SFXSearchResult* m_searchResult`, `int m_cellAmount = 20`, `CCLabelBMFont* m_pageLabel`, `CCMenuItemSpriteExtra* m_prevButton`, `m_nextButton`, `int m_libraryVersion`, `CCLabelBMFont* m_infoLabel`, `CCArray* m_sfxObjects`, `GJCommentListLayer* m_listLayer`, `CCMenuItemSpriteExtra* m_clearSearchButton`, `m_backButton`, `CCLabelBMFont* m_searchLabel`, `m_nameLabel`, `m_pathLabel`, `CCLayer* m_mainLayer` (shadowing), `CCMenuItemSpriteExtra* m_refreshButton`, `AudioSortType m_sortType = Default`, `bool m_compactMode`.

### src/Audio/FMODAudioEngine.h: header read, `.cpp` pending

**Identity.** `class FMODAudioEngine : public cocos2d::CCNode`. A singleton (`sharedEngine()`) that wraps FMOD for effects, music, channels, tweens, metering and reverb.

**Includes.** `Platform/cocos2d.h`, standard headers, `Audio/FMODAudioState.h` (whose own dependencies are missing), and `FMODSound.h`, `FMODMusic.h`, `FMODQueuedEffect.h` (missing). Also used but not included: `FMODReverbPreset` and `AudioModType` (defined in `Utils/GJEnums.h`), `FMODQueuedMusic`, `FMODSoundTween`, and the FMOD SDK (issue 3).

**Enum.** `AudioTargetType { SFXChannel = 0, MusicChannel = 1, SFXGroup = 2 }`, unscoped.

**Declared functions: 98** (counting the destructor and multi-line declarations once).
- Lifecycle (7): `sharedEngine` (static), `setup`, `setupAudioEngine`, `start`, `stop`, `update(float)`, destructor.
- Effects (17): `playEffect` ×2, `playEffectAsync` ×2, `playEffectAdvanced`, `preloadEffect`, `preloadEffectAsync`, `queuedEffectFinishedLoading`, `unloadAllEffects`, `unloadEffect`, `isEffectLoaded`, `stopAllEffects`, `pauseEffect`, `resumeEffect`, `pauseAllEffects`, `resumeAllEffects`, `countActiveEffects`.
- Music (26): `loadMusic` ×2, `loadAndPlayMusic`, `preloadMusic`, `stopAllMusic`, `stopAndRemoveMusic`, `pauseMusic`, `resumeMusic`, `pauseAllMusic`, `resumeAllMusic`, `countActiveMusic`, `getMusicLengthMS`, `getMusicTimeMS`, `getMusicTime`, `setMusicTimeMS`, `getActiveMusicChannel`, `isAnyPersistentPlaying`, `isPersistentMatchPlaying`, `getActiveMusic`, `getMusicChannelID`, `swapMusicIndex`, `triggerQueuedMusic`, `activateQueuedMusic`, `startMusic`, `isMusicPlaying`, `stopMusic`.
- Volume and fade (9): `setBackgroundMusicVolume`, `setEffectsVolume`, `getBackgroundMusicVolume`, `getEffectsVolume`, `fadeInBackgroundMusic`, `fadeInMusic`, `fadeOutMusic`, `fadeMusic`, `stopAndGetFade`.
- Global (3): `pauseAllAudio`, `resumeAllAudio`, `clearAllAudio`.
- Metering (3): `enableMetering`, `disableMetering`, `getMeteringValue`.
- Static (1): `pitchForIdx(int)`.
- Sounds and streams (4): `createStream`, `storeEffect`, `isSoundReady`, `waitUntilSoundReady`.
- Channel registry (9): `getNextChannelID`, `registerChannel`, `unregisterChannel`, `channelForChannelID`, `channelForUniqueID`, `channelIDForUniqueID`, `channelLinkSound`, `channelUnlinkSound`, `channelStopped`.
- Channel control (9): `setChannelVolume`, `setChannelVolumeMod`, `setChannelPitch`, `stopChannel`, `isChannelStopping`, `stopChannelTween`, `stopChannelTweens`, `getChannelGroup`, `getTweenContainer`.
- State (2): `saveAudioState`, `loadAudioState`.
- Per-frame updates (8): `updateBackgroundFade`, `updateChannelTweens`, `updateMetering`, `updateQueuedEffects`, `updateQueuedMusic`, `updateTemporaryEffects`, `releaseRemovedSounds`, `updateReverb`.

**Members (37, all private except the base).**
- FMOD handles: `FMOD::System* m_system`, three `FMOD::ChannelGroup*` (`m_backgroundMusicChannel`, `m_globalChannel`, `m_reverbChannel`), two `FMOD::DSP*` (`m_mainDSP`, `m_globalChannelDSP`).
- Scalars: `int m_sampleRate`; `bool` `m_reducedQuality`, `m_stopped`, `m_allAudioPaused`, `m_metering`, `m_showAudioVisualizer`; `float` `m_backgroundMusicFade`, `m_musicFadeStart`, `m_musicVolume`, `m_sfxVolume`, `m_pulse1`, `m_pulse2`, `m_pulse3`; `int` `m_lastResult`, `m_reverbPreset`, `m_musicOffset`, `m_nextChannelID`.
- Containers: channel and sound maps as listed in the header, `m_removedSounds`, `m_stoppedChannels`, `m_queuedEffects`, `m_temporarySoundPaths`.
- `FMODAudioState m_audioState` by value.

**Integrity.**
- Unresolved parameter names from decompiler offsets: `unk024` and `unk04d` in `playEffectAdvanced`, and `unknown` in `loadMusic` and `startMusic`. `playEffectAdvanced` takes 18 parameters, which may indicate a mis-split signature.
- A parameter named `override` in `playEffectAdvanced`. It is legal, because `override` is a contextual keyword, but confusing.
- Declarations are split across lines inconsistently, which makes the signatures hard to compare.

---

## Next batch

`src/Audio/MusicBrowser.cpp`, `src/Audio/SFXBrowser.cpp`. Then `src/Audio/FMODAudioEngine.cpp` on its own, since it is 44 KB.

### src/Audio/FMODAudioEngine (.h, .cpp): complete

Size: header 180 lines, `.cpp` 1,660 lines. Every method declared in the header has a definition in the `.cpp` with a matching parameter list.

**Header.**
- Includes `FMODSound.h`, `FMODMusic.h` and `FMODQueuedEffect.h`, all absent (issue 4). `FMODQueuedMusic` and `FMODSoundTween` come in through `FMODAudioState.h`, which also needs the absent `FMODSoundState.h`. The header uses `FMOD::` types without including `fmod.hpp`, so it cannot compile without those missing headers.
- Write-only members: `m_lastResult`, `m_showAudioVisualizer`, `m_pulse1`–`m_pulse3`. `m_musicOffset` is only ever 0.
- `AudioTargetType` is an unscoped enum. `FMODReverbPreset` and `AudioModType` (in `GJEnums.h`) are `enum class`, which matters for the compile findings below.

**`.cpp` behaviour, by severity.**

*Critical*
1. **Failed audio init leads to a crash.** `setupAudioEngine` returns at line 66 if `FMOD::System_Create` fails, and `m_system` is never set. The class has no constructor, so `m_system` and the group pointers are indeterminate. `setup()` then calls `preloadEffect`, which calls `m_system->createSound` (line 545). Other methods dereference `m_system` without checks. The results of `m_system->init` (line 102) and of the DSP setup (lines 115–127, where `dsp->setParameterFloat` follows an unchecked `createDSPByType`) are also ignored.
2. **`channelStopped` writes eight bytes into a four-byte `int`.** Line 1339 calls `channel->getUserData((void**)&channelID)` on an `int`. `registerChannel` (line 1260) stores the ID as the user-data pointer, so the round trip is intended, but the write is the wrong width on 64-bit builds. Read into a `void*` and cast it.
3. **Music does not play from this file.** Nothing in this file assigns a non-zero `m_channelID`: lines 712 and 769 set 0. `startMusic` (lines 1101–1108) has only an empty `if` whose body is the comment "Configurar loop points, fade, etc." So loop points, start and end, and fades are never applied. `getActiveMusicChannel` therefore always returns null, and `isMusicPlaying`, `getMusicTimeMS`, `stopMusic`, `pauseMusic`, `resumeMusic` and `setMusicTimeMS` do nothing.
4. **`loadAndPlayMusic` plays nothing for non-zero IDs.** Lines 750–755 call `loadMusic(path)`, which defaults `musicID` to 0, then call `resumeMusic(musicID)` with the caller's ID. The lookup finds no entry.

*High*
5. **Default-pitch effects are silent.** `playEffect(path)` (line 487) and `playEffectAsync(path)` (line 525) pass a pitch of `0.0f`, which reaches `channel->setPitch(0.0f)` (line 511). A pitch multiplier of zero should stop playback. I could not check this against the FMOD SDK, which is absent. The other default in the same call, volume `1.0f`, suggests the intended pitch is `1.0f`.
6. **Effects volume is applied twice.** `playEffect` multiplies by `m_sfxVolume` (line 510). `setEffectsVolume` also sets that value on `m_globalChannel` (line 1125), which every effect plays through (line 507). The effective gain is the square of the setting.
7. **Errored sounds count as ready.** `isSoundReady` (line 482) tests `(state & 0xFFFFFFFD) == 0`, which is true for `FMOD_OPENSTATE` values 0 (READY) and 2 (ERROR). `updateQueuedEffects` (lines 333–337) therefore stores a failed load, and `updateQueuedMusic` (line 353) passes it on. `releaseRemovedSounds` (line 412) and `updateTemporaryEffects` (line 394) also treat only READY and PLAYING as finished, so an errored sound is never released. The enum values come from the FMOD SDK headers, which are absent, so check them against `fmod_common.h`.
8. **Busy wait on the game thread.** `waitUntilSoundReady` (lines 467–471) polls `getOpenState` in a tight loop with no sleep and no timeout. It is called from `preloadMusic` (line 762), and from `setMusicTimeMS` whenever `dontWait` is false (line 938). A non-blocking stream stuck in CONNECTING, BUFFERING or SEEKING keeps the game thread spinning until it resolves.
9. **Background music fades are wrong for most fade values** (`updateBackgroundFade`, lines 189–266).
   - The completion checks at lines 212 and 234 compare a normalised progress (0 to 1) with the fade duration. For a fade below 1 the fade ends early. With a fade of 0.5 it stops at the volume 0.5 after 0.25 s.
   - When progress reaches 1 on the first division, the code falls through to line 254, which divides again. For a fade of `F` above 1, the volume drops to `1/F` at `F` seconds and reaches full volume only at `F²` seconds. With a fade of 2 that is a drop from 1 to 0.5 at 2 s, then a climb to full volume at 4 s.
   - Line 201 computes `progress` after line 200 has overwritten `m_musicFadeStart`, so it is always 0 on the first frame. The fade starts cleanly, but the line reads as though it were meant to measure something.
   - `m_musicFadeStart == 0` is also the "no fade" marker (line 191). A fade started when `elapsed` is exactly 0 never runs.

*Medium*
10. **Leaks and overwrites.**
    - `playEffect` (lines 503–505): when a sound is not cached, it creates an `FMOD::Sound` but never stores it in `m_fmodSounds` or `m_removedSounds`. Each play of an uncached effect leaks the sound.
    - `playEffect` (line 499) increments `m_playCount` for cached sounds. `channelLinkSound` (line 1315) is never called in this file, and `channelUnlinkSound` (line 1322) only decrements linked sounds. The count only goes up, so `updateTemporaryEffects` never removes anything.
    - `storeEffect` (line 574) overwrites an existing `m_fmodSounds` entry, losing its `m_playCount`, and does not release the old `FMOD::Sound`.
    - `loadMusic` (line 720) and `preloadMusic` (line 774) overwrite `m_fmodMusic[musicID]` without releasing or stopping the previous sound or channel.
    - `loadMusic` returns silently when `createStream` fails (line 701), but `updateQueuedMusic` (line 361) still advances the queue to state 1, so the failure is invisible.
    - `unloadAllEffects` (lines 613–626) removes the preloaded sounds from `m_fmodSounds` but queues only non-preloaded sounds for release. The six sounds from `setup()` leak. Setting `m_nextChannelID = 0` (line 625) also resets the ID counter while channels are still registered in `m_channelIDToChannel`. New channels then overwrite live entries (line 1261), which orphans their `FMOD::Channel*`.
    - The destructor (lines 1653–1660) releases only `m_system`, not the groups, DSPs, cached sounds or `m_removedSounds`. The singleton is never deleted, so this only matters if it is.
11. **The queued-effect path drops its parameters.** `playEffectAdvanced` (lines 533–540) uses only `path`, `volume` and `pitch`, and passes pan as `0.0f`. It ignores speed, FFT, reverb, start, end, fades, loop, effect ID, override, channel, unique ID, minimum interval and group. Its comment, "Implementación avanzada", marks it as a stub. `queuedEffectFinishedLoading` (lines 578–611) therefore plays queued effects with none of their settings.
12. **The loop flag is never applied.** `createStream` calls `setLoopCount(0)` (line 746), and `music.m_loop` (line 708) is stored and then read only by the empty `startMusic`.
13. **Metering, reverb presets and the visualizer are stubs.**
    - `updateMetering` (lines 320–326) has an empty body. `getMeteringValue` (line 1242) returns 0.
    - `updateReverb` (lines 424–460): the preset branch (lines 436–443) is empty, so every preset gets the same twelve hard-coded parameters. `m_reverbPreset` is still updated, so the stored value does not match what is applied.

*Low*
14. `isAnyPersistentPlaying` (lines 958–968) returns true when any entry has `m_isPersistent` set. It does not check that anything is playing. `m_isPersistent` is always false in this file, so the function always returns false here.
15. `resumeAllAudio` (lines 1212–1220) unpauses `m_globalChannel`, which `pauseAllEffects` (line 669) may have paused on purpose. A pause and resume cycle therefore resumes effects the game had paused. `pauseAllAudio` does not touch music channels.
16. **Parameter naming.** Most music methods name their argument `channel` (`getMusicLengthMS`, `getMusicTimeMS`, `pauseMusic`, `resumeMusic`, `fadeInMusic`, `fadeOutMusic`, `fadeMusic`, `getMusicTime`) but use it as a music ID, the key of `m_fmodMusic`. `isChannelStopping` takes a channel ID. Check which is meant before relying on these.
17. **Volume paths disagree.** For `SFXChannel`, `setChannelVolume` writes the volume straight to the channel and ignores `m_volumeModForEffectChannels`. `getChannelGroup` (line 1521) multiplies volume by mod for groups. For groups, `setChannelVolume` and `setChannelVolumeMod` also reset each other's state (lines 1361 and 1401).
18. **Fade timing precision and naming.** Fade end points are computed through `float` (lines 1157, 1172, 1187). That is exact only up to 2²⁴ samples, about 6.3 minutes at 44.1 kHz, so later fade points drift by a few samples. `stopAndGetFade` only reads the volume, despite its name.
19. `updateChannelTweens(float dt)` ignores `dt` and reads `m_audioState.m_interval` (line 287). A tween with `m_duration == 0` divides by zero (line 289), and the resulting NaN is passed to `setChannelVolume`.
20. `createStream` (lines 723–748) treats only a leading `/` as absolute, so Windows drive paths such as `C:\…` get `file://` prepended. That likely fails. `memset` (line 734) is used without `<cstring>`.
21. Smaller points: `updateQueuedEffects` (line 335) assigns `storeEffect`'s return value to an unused variable. `setupAudioEngine` is public and would build duplicate groups and DSPs if called twice. `streamBufferSize` and `version` (lines 68–73) are unused. `playEffectAsync` (line 528) is identical to `playEffect`, so its name is misleading.

**Compile-level (as reconstructed).**
- `GameManager::getGameVariable(gameManager, …)` at lines 76 and 90: see issue 12.
- `Volume` and `Pitch` (lines 299 and 303) are used unscoped, but `AudioModType` is `enum class` (`GJEnums.h:422`). They must be written `AudioModType::Volume` and `AudioModType::Pitch`.
- `FMODReverbPreset` is `enum class` (`GJEnums.h:369`) but is compared and assigned as an integer: `m_reverbPreset != preset` (line 426), `preset != 0` (line 436), `preset - 1` (line 438), `m_reverbPreset = preset` (line 458). Each needs a cast.
- `AppDelegate::get()` (line 143) is not declared in `AppDelegate.h` by grep. It is used across the repo (for example `PlayLayer.cpp`), so it is probably declared elsewhere. I have not counted it as an issue.

**Integrity.** The FMOD SDK headers are absent (`fmod.hpp`, `fmod_errors.h`), so `FMOD_OPENSTATE`, `FMOD_TIMEUNIT_MS` and the other SDK types and values cannot be checked here. The enum values in finding 7 come from the public FMOD API, not from this repo.

### src/Cells: AchievementCell, ArtistCell, CommentCell, CustomMusicCell (.h, .cpp): complete

Sizes: `AchievementCell.cpp` 226 lines, `ArtistCell.cpp` 150, `CommentCell.cpp` 598, `CustomMusicCell.cpp` 74, and the headers are 26, 26, 47 and 21 lines. All four classes derive from `TableViewCell` (or from `CustomSongCell`, for `CustomMusicCell`). `TableViewCell` is a `CCLayer`. Its constructor takes `(const char* identifier, float width, float height)`, sets `m_width`, `m_height` and `m_tableView` (null), and creates `m_backgroundLayer` and `m_mainLayer`. There is no default constructor. The base is documented in issue 14.

**`AchievementCell` (.h, .cpp)**

*High*
1. **`create` drops its arguments and cannot compile.** `create(identifier, width, height)` calls `new AchievementCell()`, which the header does not declare. The three-argument constructor is also not declared in the header. Its body calls `TableViewCell::TableViewCell(this, identifier, width, height)`, which is not legal C++, since a base constructor cannot be called from a constructor body. The cell's width and height never reach the base.
2. **`init()` runs twice.** The constructor calls it (line 24) and `create` calls it again (line 10), so each cell gets two sets of background and main layers.
3. **Wrong `UnlockType` enumerators.** Line 100 uses `UnlockType::Ufo`, and line 101 uses `UnlockType::Wave`. `GJEnums.h:804` has no such names. It has `Bird` and `Dart`, which are the values the `bird` and `dart` branches mean.
4. **`GJItemIcon::create` with eight arguments (line 112)** is not declared. The header declares only `createBrowserItem(UnlockType, int)`.
5. **Unchecked dictionary lookups.** Lines 62, 85, 144 and 160 cast the result of `objectForKey` or `valueForKey` to `CCString*` and dereference it. A missing key crashes the cell. Line 160 also builds the key at runtime from `isEarned`.
6. **Unchecked sprite results.** Lines 73, 74 and 128 use `createWithSpriteFrameName`, which returns null when a frame is missing, and then call `getContentSize()` on the result. Lines 73 and 128 also cast a `CCSprite*` to `GJItemIcon*` with a C-style cast. That is only valid if `GJItemIcon` derives from `CCSprite`, which I have not confirmed.

*Medium*
7. **`GameToolbox::split` (line 89)** is not declared in `Utils/GameToolbox.h`, and no repo header declares it.
8. **Shadowed members.** The header redeclares `m_backgroundLayer`, `m_mainLayer`, `m_width` and `m_height` (issue 14). `init()` assigns the new copies and adds them as children. The base's layers stay in the tree, unused. The base's layers are transparent (`ccc4(0,0,0,0)`), so the display is unaffected, but the tree is larger than intended.

*Low*
9. `draw()` hard-codes the line colour and width, and draws the top and bottom edges. That is intended, but the `ccDrawColor4B` call relies on the GL state set by the previous draw.

**`ArtistCell` (.h, .cpp)**

*High*
1. **Not derived from `TableViewCell`.** The header declares `class ArtistCell {` with no base. The constructor (`.cpp` line 8) initialises `TableViewCell(charPtr, value, value2)`, which only compiles with a base. `onNewgrounds` and `onYouTube` also cannot be `CCMenuItemSpriteExtra` targets, because the target parameter is `CCObject*` and `ArtistCell` is not a `CCObject`.
2. **Layers are never assigned.** The header's own `m_mainLayer` and `m_backgroundLayer` are never set. `init()` (lines 30–34) sets only `m_songInfo`. `loadFromObject` (line 38) therefore calls `removeAllChildrenWithCleanup` on null, and `updateBGColor` (line 143) calls `setColor` on null.
3. **`ButtonSprite::create` with ten arguments (lines 56–67)** does not match the one-argument declaration (issue 16).

*Medium*
4. **URLs are built from unvalidated library data.** `onNewgrounds` (line 112) builds `"https://" + m_artistName + ".newgrounds.com"`, and `onYouTube` (line 123) builds `"https://www.youtube.com/" + m_youtubeChannel`. Neither value is encoded or checked. Both come from the song library response: `SongInfoObject.cpp:72–76` and `:110–114` read them from the parsed dictionary. `artistName` is not URL-decoded, unlike `songUrl`. An artist name containing `/`, `#` or `?` changes the destination. For example, `evil.example/#` produces `https://evil.example/#.newgrounds.com`. The fix is to validate the name against an allow-list of characters, or to percent-encode it, before concatenation.

*Low*
5. `m_tableViewCell` is declared and never used.

**`CommentCell` (.h, .cpp)**

*Critical as reconstructed*
1. **Shadowed base members.** The header redeclares `m_iconSprite`, `m_likeLabel`, `m_comment`, `m_compactMode`, `m_width`, `m_height`, `m_accountComment`, `m_backgroundLayer` and `m_mainLayer`. The base constructor sets only the base copies of `m_width`, `m_height`, `m_backgroundLayer` and `m_mainLayer`. As written, `loadFromComment` line 77 (`m_backgroundLayer->setOpacity(255)`) dereferences null the first time a cell is loaded, and every `m_width` and `m_height` read is zero.

*High*
2. **Use-after-free on `m_likeLabel` and `m_iconSprite`.** `loadFromComment` calls `removeAllChildrenWithCleanup(true)` (line 88) but never resets `m_likeLabel` or `m_iconSprite`. Two paths return early without creating them again: a deleted comment (lines 90–92) and a spam comment (line 354). The like branch is also skipped when `m_unkMultiplayerBool` is true (line 358). In each case the two pointers still point at freed children. A later `likedItem` on that comment calls `incrementLikes` → `updateLabelValues` (lines 577–594), which writes to `m_likeLabel` and `m_iconSprite`. This happens when a user votes on a comment that is shown as spam or deleted. The fix is to null both pointers at the top of `loadFromComment`.
3. **`likedItem` is never called through the override.** `CommentCell` declares `likedItem` as `virtual … override` (header line 19), but `LikeItemDelegate::likedItem` is not virtual (`LikeItemDelegate.h:7`). The like layer holds the cell as a `LikeItemDelegate*` (`likeLayer->m_likeDelegate = this`, line 536), so a call through that pointer goes to the base's version, which does nothing. Vote counts would never update after a like. Making the base method virtual fixes this.
4. **`GJComment` lacks most fields this class uses** (cross-file issue 15). It has no `m_userName` (the header has `m_username`), no `m_unkMultiplayerBool`, `m_isSpam`, `m_modBadge`, `m_percentage`, `m_hasLevelID`, `m_color` (the header has `m_colorR`, `m_colorG` and `m_colorB`), or `m_commentDeleted`. It declares `m_userScore` as `int`, but lines 125–134 use it as a `GJUserScore*`.
5. **`go to level` ignores the level ID.** `onGoToLevel` computes `levelId` (lines 483–488), negates it for daily levels, and never uses it. The search object gets only `m_searchMode` (line 491). `GJSearchObject.h` declares no level-ID field, so the button opens a level browser that does not select the level. The computed ID is dead code.
6. **`FLAlertLayer::create` is called with the wrong arguments** (line 453, issue 16). The first argument is `this`, a `CommentCell*`, where the declaration takes a `const char*` title.
7. **`TextArea::create` with a `CCPoint` as its last argument** (line 281, issue 16). The parameter is `int`.
8. **`ButtonSprite::create` with four arguments** at lines 315 and 336 (issue 16).
9. **Undeclared in the repo:** `colorAllCharactersTo` (lines 289, 297, 299) is not declared in `TextArea.h`, and `CCLayer` does not declare it either. `GameLevelManager.h` (line 5) does not exist in the repo (issue 15).

*Medium*
10. **`onLike` naming and argument use.** For level comments, `accountId` is set to `m_levelID` (line 518) and passed to `LikeItemLayer::create` as `parentID`. The name is misleading, and the check `hasLikedItemFullCheck(type, itemId, accountId)` depends on that meaning. Confirm against `LikeItemLayer` before renaming.

*Low*
11. `CommentCell` has no `create` method. The header declares only the constructor. Callers that use `CommentCell::create` would fail to link. I did not search for callers.
12. Comment text is rendered through the rich-text tags (`<cy>`, `<cr>`, `</c>`). A comment's own text can therefore apply colour tags. This is a styling issue, not a security one.

**`CustomMusicCell` (.h, .cpp)**

*High*
1. **`create` drops its arguments and does not compile.** It calls `new CustomMusicCell()`, which has no default constructor, since `CustomSongCell` and `TableViewCell` both need arguments. The `identifier`, `width` and `height` parameters are never used, so the base never gets the cell size.
2. **`loadFromObject` and `updateBGColor` are marked `override`, but `CustomSongCell::loadFromObject` is not virtual** (`CustomSongCell.h:15`, issue 17). `updateBGColor` in `CustomSongCell.h` is also marked `override`, but the bases I checked (`TableViewCell`, `CCLayer`) do not declare it. Check `CustomSongDelegate` before concluding. That check belongs to the `CustomSongCell` batch.

*Medium*
3. **`m_tableView` is dereferenced without a check** (line 35, `m_tableView->m_cellDelegate`). Its only assignment in the repo is `BoomListView.cpp:27`. A cell created anywhere else has a null `m_tableView`. The same unchecked dereference appears in `CustomSongCell.cpp:107` and `:115`.
4. **Shadowed members** (issue 14). `CustomMusicCell` declares its own `m_songInfoObject` and `m_selected`. `loadFromObject` sets the copies, but `CustomSongCell`'s methods (`getActiveSongID`, `songIDChanged`, `onDelete`) read the base copies, which are never set for this class.

*Low*
5. `m_selected` is computed at line 58 and never read in this file.
6. `CustomSongWidget::create` takes nine arguments, and the call at lines 41–51 matches that declaration (`CustomSongWidget.h:31`). The `isLibrary` fallback to `true` when no delegate is set is intended.

**Noted while checking, for the `SongInfoObject` batch.** `SongInfoObject::copyValues()` (`Models/SongInfoObject.cpp:28–38`) assigns each field to itself, for example `m_youtubeChannel = m_youtubeChannel`. These are no-ops. The source the copy was meant to read from is not in scope here.

### src/Cells: CustomSFXCell, CustomSongCell (.h, .cpp): complete

Sizes: `CustomSFXCell.cpp` 116 lines and `.h` 27; `CustomSongCell.cpp` 140 and `.h` 31. `CustomSFXCell` derives from `TableViewCell` and `CustomSFXDelegate`. `CustomSongCell` derives from `TableViewCell` and `CustomSongDelegate`. The delegate headers are covered by issue 18.

**`CustomSFXCell` (.h, .cpp)**

*High*
1. **`create` drops its arguments and cannot compile** (lines 6–16). This is the same pattern as `AchievementCell` and `CustomMusicCell`: `new CustomSFXCell()` with no default constructor, and `identifier`, `width` and `height` are unused.
2. **The base class `CustomSFXDelegate` is not declared** in its header (issue 18). `sfxObjectSelected` (line 63) is marked `override` and cannot resolve.
3. **`cellPerformedAction` is not declared** on `TableViewCellDelegate`, but line 67 calls it through a `TableViewCellDelegate*` (issue 18).

*Medium*
4. **Unchecked pointers.** `sfxObjectSelected` (line 65) and `getActiveSFXID` (line 77) dereference `m_tableView` without a check. `shouldReload` (line 72) dereferences `m_sfxObject`, which is null until `loadFromObject` runs. The only assignment to `m_tableView` in the repo is `BoomListView.cpp:27`.
5. **`updateBGColor` is marked `override`** (header line 16). Issue 19.

*Low*
6. `sfxObjectSelected` ignores its `object` argument (line 63) and sends `m_listType` as the list type. `init` sets `m_listType` to 0, so the action always carries 0 unless something else sets it. Check that.
7. Non-compact mode never highlights the selected SFX (lines 87–90). Only compact mode does (lines 91–101). Check whether that is intended.
8. `draw` (lines 31–41) is identical to `CustomSongCell::draw` and `AchievementCell::draw`. It could move to `TableViewCell`.

**`CustomSongCell` (.h, .cpp)**

*High*
1. **`create` drops its arguments and cannot compile** (lines 8–18). Same pattern as above.
2. **`isMusicPlaying` is called with a path** (line 88). `onDelete` passes a `std::string` to `FMODAudioEngine::sharedEngine()->isMusicPlaying(path)`. The declaration is `bool isMusicPlaying(int musicID)` (`FMODAudioEngine.h:78`). That is a compile error, and the intended check never runs. The fix is to look up the song's music ID and pass that (see issue 9).
3. **Deleting one song stops all music.** Even with the argument fixed, line 90 calls `stopAllMusic(true)`. That stops every music channel and clears all of `m_fmodMusic` (`FMODAudioEngine.cpp:784–806`), including the menu music. Only the song being deleted should stop, through `stopAndRemoveMusic(id)` (`FMODAudioEngine.h:59`).
4. **Deletion has no confirmation.** `onDelete` (lines 81–98) removes the song's files immediately. `CommentCell` asks for confirmation before a destructive action (`CommentCell.cpp:451–461`), so the two are inconsistent. Add a confirmation step, or confirm that the immediate delete is intended.
5. **`cellPerformedAction` is not declared** (issue 18). `songIDChanged` (line 117) passes the magic value `15`, which this file does not define.
6. **Delegate interface does not resolve** (issue 18). `songIDChanged`, `getLevelSettings` and `getSongFileName` are marked `override` (`CustomSongCell.h:20, 23, 24`). The base declares `songIDChanged` non-virtual, and it does not declare `getLevelSettings` or `getSongFileName` at all. `LevelSettingsObject` (line 23) is also not declared in this header or in any header it includes. `Models/LevelSettingsObject.h` is never included.

*Medium*
7. **Unchecked `m_tableView` dereferences** at lines 97, 107 and 115 (`deleteTableViewCell`, `getActiveSongID`, `songIDChanged`). This is the same risk as in `CustomSFXCell`.
8. **`shouldReload`** (line 102) dereferences `m_songInfoObject`, which is null until `loadFromObject` runs.
9. **Stub implementations of the delegate interface.** `getLevelSettings` (lines 120–123) returns `nullptr`, and `getSongFileName` (lines 125–128) returns `""`. Any caller that treats these as real values will fail on this cell. I have not checked the callers.
10. **`updateBGColor` is marked `override`** (header line 17). Issue 19.
11. **`songIDChanged` ignores its `id` argument** (line 113). It sends list action `15` for every song.

*Low*
12. **`CCMenu::create(deleteBtn, nullptr)` (line 74)** passes `nullptr` as the variadic terminator. Cocos2d expects `NULL`. Passing `nullptr` through `...` is undefined behaviour in C++.
13. **Shadowed members.** `m_songInfoObject` and `m_selected` are protected here, and `CustomMusicCell` redeclares both (issue 14). Methods that `CustomMusicCell` inherits from this class read the base copies.

**Integrity.** `TableViewCellDelegate.h` is complete for what it declares, but it lacks `cellPerformedAction`. `CustomSongDelegate.h` is a complete class, but its methods are non-virtual and two of them are missing (issue 18). `CustomSFXDelegate.h` is not a valid header (issue 18). The `Delegates` batch will record the `.cpp` files for both delegates.

### src/Cells: GJLevelScoreCell, GJLocalLevelScoreCell, GJMessageCell, GJRequestCell (.h, .cpp): complete

Sizes: `GJLevelScoreCell.cpp` 168 lines and `.h` 25; `GJLocalLevelScoreCell.cpp` 62 and `.h` 23; `GJMessageCell.cpp` 265 and `.h` 38; `GJRequestCell.cpp` 277 and `.h` 38. All four derive from `TableViewCell` directly. Each redeclares the four base members (issue 14), and none of them declares its own `init()` in a way the base supports (issue 20).

**`GJLevelScoreCell` (.h, .cpp)**

*High*
1. **Shadowed members** (issue 14). `m_width`, `m_height`, `m_mainLayer` and `m_backgroundLayer` are redeclared (`.h` lines 21–24). As reconstructed, `loadFromScore` positions everything from a zero `m_height` (lines 34–141), and `m_backgroundLayer->setColor` on line 92 hits a null pointer.
2. **`init() override`** (`.h` line 13, issue 20).
3. **`m_userScore` is not retained** (line 29). The score is stored and then read later by `onViewProfile` and the layout code. `GJMessageCell` and `GJRequestCell` retain their objects. If the caller releases the score, this cell holds a dangling pointer.
4. **`m_unkString` is concatenated with a string literal** (line 134). `m_unkString` is an `int` (`GJUserScore.h:90`). `int + " ago"` is pointer arithmetic into the literal, not string concatenation. The text then starts at an arbitrary offset into `" ago"`, and offsets past the literal read out of bounds. The field's real type needs confirming, and the value needs formatting before it is appended.
5. **`GJUserScore::isCurrentUser` is called statically** (line 91). The declaration is `bool isCurrentUser();` (`GJUserScore.h:31`), a non-static member. Same pattern as issue 12.
6. **`loadFromScore` does not check `score` for null** (line 29, then dereferenced from line 37). `GJRequestCell::loadFromScore` does check.

*Low*
7. `CCMenuItemSpriteExtra::create` is called with three arguments (line 80). This is the existing base-class issue (issues 1–8).
8. The coin loop (lines 120–131) takes its count from `m_secretCoins` with no upper bound. A bad server value creates that many sprites.
9. The current-user highlight set in `loadFromScore` (line 92) is overwritten if `updateBGColor` runs afterwards. The result depends on the order the table calls them in.

**`GJLocalLevelScoreCell` (.h, .cpp)**

*High*
1. **Shadowed members** (issue 14, `.h` lines 19–22). The layout uses a zero `m_height`, and `m_backgroundLayer` is null.
2. **`init() override`** (`.h` line 12, issue 20).
3. **`m_currentScore` is not a member of `GJLocalScore`** (line 49). `GJLocalScore.h` declares only `m_points` and `m_type`. Compile error.
4. **No retain and no null check** (lines 23–28). The score is stored and then dereferenced immediately, with the same ownership risk as `GJLevelScoreCell`.

*Low*
5. `draw` (lines 10–16) is identical to the other score cells and could move to `TableViewCell`.

**`GJMessageCell` (.h, .cpp)**

*High*
1. **Shadowed members** (issue 14, `.h` lines 34–37). Layout uses zero `m_height` throughout.
2. **`init() override`** (`.h` line 16, issue 20).
3. **Missing protocol bases** (issue 21). `FLAlertLayer::create(this, …)` (line 176), `UploadActionPopup::create(this, …)` (line 138) and `manager->m_uploadActionDelegate = this` (line 132) pass `this` as a callback target, but the cell inherits neither `FLAlertLayerProtocol` nor `UploadPopupDelegate`.
4. **Release before retain** (lines 40–44). `loadFromMessage` releases the old message, then assigns the new one, then retains it. If the same message is loaded again (a refresh) and the cell held the only reference, `release()` frees it and `retain()` then writes to freed memory. `CommentCell::loadFromComment` retains first, which is the safe order. `GJRequestCell` has the same problem (below).
5. **Null dereferences in callbacks.** `uploadActionFailed` (line 237) and `uploadActionFinished` (line 247) read `m_message->m_messageID` before any null check. `GJRequestCell`'s versions check first. A callback that arrives before any message is loaded crashes.
6. **`ButtonSprite::create` with nine arguments** (lines 53, 61), against the one-argument declaration (issue 16).
7. **`FLAlertLayer::create` with six arguments** (line 176, issue 16).
8. **`CCMenuItemSpriteExtra::create` with three arguments** (lines 54, 63, 75). Existing base-class issue.
9. **`GameLevelManager` symbols** (`deleteUserMessages`, `userInfoForAccountID`, `getStoredUserMessage`, `m_uploadActionDelegate`) are not declared in the repo (issue 15).

*Medium*
10. `FLAlert_Clicked` (line 139) overwrites `m_popup` without closing the old popup. It only clears that popup's delegate (line 135). A second delete started before the first popup closes leaves the first popup on screen with no delegate.
11. `markAsRead` (line 158) computes the account ID as `m_accountID - m_unkInt1`. The second field is unnamed, so the purpose of the subtraction is unclear.
12. `uploadActionFinished` compares `response` with the magic value `39` (line 252). The response codes are not defined in this file.

**`GJRequestCell` (.h, .cpp)**

*High*
1. **Shadowed members** (issue 14, `.h` lines 34–37).
2. **`init() override`** (`.h` line 16, issue 20).
3. **Missing protocol bases** (issue 21): `FLAlertLayer::create(this, …)` (line 173), `UploadActionPopup::create(this, …)` (line 134) and `manager->m_uploadActionDelegate = this` (line 131).
4. **Release before retain** (lines 41–45). The same order as `GJMessageCell`, with the same risk.
5. **`ButtonSprite::create` with nine arguments** (lines 83, 89, issue 16).
6. **`FLAlertLayer::create` with six arguments** (line 173, issue 16).
7. **`CCMenuItemSpriteExtra::create` with three arguments** (lines 76, 84, 91). Existing base-class issue.
8. **`GameLevelManager` symbols** (`friendRequestFromAccountID`, `deleteFriendRequests`, `userInfoForAccountID`, `m_uploadActionDelegate`) are not declared in the repo (issue 15).

*Medium*
9. **Callbacks ignore `id` when no request exists.** `uploadActionFailed` (line 238) and `uploadActionFinished` (line 257) return early on an `id` mismatch only when `request` is non-null. When the request is already gone, they update this cell's popup for any `id`, so a response for a different request can be shown here.
10. `FLAlert_Clicked` (line 135) overwrites `m_popup` without closing the previous popup, as in `GJMessageCell`.

*Low*
11. `markAsRead` (line 141) dereferences `m_score` without a check. Its callers check first, but the method is public.
12. `loadFromScore` writes `"Unknown"` back into the shared score object (line 70), so every later reader sees that name.
13. `uploadActionFinished` compares `response` with the magic value `30` (line 263).
14. `GameManager::sharedState()` (line 54) is used without including `Managers/GameManager.h`. It depends on a transitive include.

**Integrity.** `CCMenuItemToggler.h` matches the calls in both message cells (`create` takes `(CCNode*, CCNode*, CCObject*, SEL_MenuHandler)` and `toggle(bool)` exists). `ProfilePage::create`, `GJMessagePopup::create`, `FriendRequestPopup::create`, `GameToolbox::pointsToString`, and `GameToolbox::msToTimeString(int, int)` all match their calls. `GJUserMessage` and `GJLocalScore` match their uses, apart from `m_currentScore` (above). The cells split on ownership: `GJLevelScoreCell` and `GJLocalLevelScoreCell` store without retaining, and `GJMessageCell` and `GJRequestCell` retain. The first pair needs the same fix as the second.

### src/Cells: GJScoreCell, GJUserCell, GameCell, LevelCell (.h, .cpp): complete

Sizes: `GJScoreCell.cpp` 261 lines and `.h` 28; `GJUserCell.cpp` 310 and `.h` 35; `GameCell.cpp` 76 and `.h` 25; `LevelCell.cpp` 790 and `.h` 42. All four derive from `TableViewCell` and redeclare its members (issue 14), so their layout code runs against zero sizes and null layers, as reconstructed. `LevelCell` has the most findings of any file so far in `src/Cells`.

**`GJScoreCell` (.h, .cpp)**

*High*
1. `score->m_leaderboardStat` (`.cpp` lines 99–100) is not a member of `GJUserScore`. The class has `m_leaderboardMode`, a bool (`GJUserScore.h:89`). Compile error. The switch at lines 99–116 cannot run as written.
2. `GJUserScore::isCurrentUser(score)` (line 78) calls an instance method statically (`GJUserScore.h:31`). Issue 12 pattern.
3. `loadFromScore` does not check `score` for null, and line 34 dereferences it.
4. `m_score = score;` (line 32) stores the pointer without retaining it. `onViewProfile`, `onMoreLevels` and `FLAlert_Clicked` read it later, and the destructor (lines 261–262) does not release it. Same ownership split as `GJLevelScoreCell`.
5. Shadowed members (issue 14, `.h` lines 25–28). `m_mainLayer` at line 31 is null as reconstructed, so `loadFromScore` crashes on entry.
6. `init() override` (`.h` line 14, issue 20).
7. `GameLevelManager::sharedState()->banUser` (line 200). `GameLevelManager.h` is absent from the repo (issue 15).
8. `CCMenuItemSpriteExtra::create` with three arguments (line 65). Base-class arity issue.

*Medium*
9. `onViewProfile` dereferences `director->getRunningScene()` (lines 236–237) with no null check.
10. The ban path cannot run. `onBan` (lines 204–206) is empty, and nothing in this file creates the alert with tag 101 that `FLAlert_Clicked` (line 199) checks for.
11. `onMoreLevels` (lines 212–217), `onBan` and `onCheck` are not bound to any menu item in `loadFromScore`, so they are dead as written.
12. `playerPos` (line 68) is read before the type-2 move at lines 74–76. The name and stat labels keep the old position, while only the player sprite moves.

*Low*
13. `onBan` and `onCheck` contain only `//Empty func` (lines 205, 209).
14. `scoreType` is compared with bare numbers 1 and 2 (lines 55, 74, 80, 230), and the file does not name them.
15. `std::swap` (lines 103, 107, 111) is used without `<utility>` or `<algorithm>`. It compiles only if a transitive include supplies it.

**`GJUserCell` (.h, .cpp)**

*High*
1. Release before retain (lines 38–41, then 47–48). If the same score is reloaded and holds the only reference, `release()` frees it and `retain()` writes to freed memory. Same risk as `GJMessageCell` and `GJRequestCell`.
2. Shadowed members (issue 14, `.h` lines 32–35). `m_mainLayer` (line 36) is null as reconstructed, so `loadFromScore` crashes on entry. `m_width` and `m_height` are zero in every positioning expression (lines 56, 94, 100, 110, 118).
3. `init() override` (`.h` line 15, issue 20).
4. `ButtonSprite::create` with nine arguments (lines 90, 96), against a one-argument declaration (issue 16).
5. `FLAlertLayer::create` with six arguments and `this` first (lines 182, 204, 230). `FLAlertLayer.h` declares only the three-argument form, and it types the description as `const std::string*` where these calls pass a `const char*` (issues 16, 21).
6. Missing protocol bases (issue 21). `UploadActionPopup::create(this, …)` (lines 150, 162, 170) and `manager->m_uploadActionDelegate = this` (lines 144, 156, 168) pass a `GJUserCell*` where an upload delegate is expected.
7. `GameLevelManager` members `unblockUser`, `removeFriend`, `deleteSentFriendRequest`, `friendRequestFromAccountID` and `m_uploadActionDelegate` are not declared in the repo (issue 15).

*Medium*
8. The tag 3 branch (lines 166–173) does not clear the previous popup's delegate, unlike tags 1 and 2 (lines 146–148, 158–160). It also overwrites `m_uploadPopup` without closing the old popup, as `GJMessageCell` does.
9. `CCMenuItemSpriteExtra::create` with three arguments at lines 80, 91, 97, 107 and 115.
10. `onClosePopup` (lines 194–197) clears `m_uploadPopup` without checking that `popup` is the current one.
11. `loadFromScore` writes `"Unknown"` into the shared score (line 74), so every later reader sees that name.
12. `uploadActionFinished` compares `response` with the bare numbers 30, 33 and 35 (lines 293–298). The file does not define them.

*Low*
13. `m_userName` goes into rich-text alert markup unescaped (lines 207, 233). A name containing tags such as `</c>` changes how the alert renders.
14. `CCString::createWithFormat(...)->getCString()` (lines 207, 233) passes a pointer owned by an autorelease pool into `FLAlertLayer::create`. That is safe only if the alert copies the string before the pool drains.
15. `onRemoveFriend`, `onCancelFriendRequest` and `onUnblockUser` repeat the same guard and alert setup. One helper would remove the duplication.

**`GameCell` (.h, .cpp)**

*High*
1. Shadowed members (issue 14, `.h` lines 20–24). `loadFromString` (line 25), the layout at line 59 and `updateBGColor` (lines 66–73) all run against null or zero members, as reconstructed.
2. `init() override` (`.h` line 12, issue 20).
3. The `CCSprite::create` result is not checked (line 48). A missing `promo_*.png` gives a null sprite, which line 51 passes straight into `CCMenuItemSpriteExtra::create`.

*Medium*
4. The promo link ignores its input. All six branches of the prefix chain (lines 30–42) assign `https://www.geometrydash.com/game/`, and `str` is never appended. Every promo opens the same generic page.
5. The prefix chain is dead logic, because all six branches produce the same string.

*Low*
6. `str` goes into an asset path (line 47) with no validation.
7. `draw()` (lines 11–17) draws only the top line. Every other score cell draws both.
8. Even rows use blue `(0, 0, 255)` (line 70). Other cells use the brown palette (`GJScoreCell.cpp:254, 256`). Confirm whether this is intended.
9. `m_unk230` (`.h` line 25, set at `.cpp` line 20) is never read in this file.
10. `CCMenu::create(menuItem, nullptr)` (line 57) passes `nullptr` through the variadic terminator, as `CustomSongCell.cpp:74` does.

*Verified:* `CCMenuItemSpriteExtra::create` with four arguments (line 51) matches its declaration. `m_colorEnabled` and `m_animationEnabled` exist (`CCMenuItemSpriteExtra.h:34–35`), and `setSizeMult` exists (line 21).

**`LevelCell` (.h, .cpp)**

*High, compile errors as reconstructed*
1. `new LevelCell(" ", width, height)` (`.cpp` line 15). The header declares no constructor, so the only one is the implicit default. Nothing takes `(const char*, float, float)`.
2. `m_levelType` is used (lines 51, 54, 116) but is declared neither in `LevelCell.h` nor in `TableViewCell.h`.
3. `LevelType::Editor` (lines 54, 116). No `LevelType` is declared in the repo. The enum is `GJLevelType` (`GJGameLevel.h:10`, `GJEnums.h:933`).
4. `DifficultySize::Short` (line 343). No `DifficultySize` is declared in the repo. `GJDifficultySprite::create` takes a `GJDifficultyName` (`GJDifficultySprite.h:24`).
5. `GJGameLevel::getCoinKey(m_level, i)` (line 405). `getCoinKey` is an instance method taking one `int` (`GJGameLevel.h:42`). Issue 12 pattern.
6. `virtual ~LevelCell() override;` (`.h` line 17). `TableViewCell`'s destructor is not virtual (`TableViewCell.h:13`), so `override` on it is rejected.
7. `init() override` (`.h` line 15, issue 20).
8. `creatorLabel->setEnabled(false)` (line 245). `setEnabled` is a `CCMenuItem` method, and `creatorLabel` is a `CCLabelBMFont`. The intent was to disable the creator button. That button is created after this line (line 248) and stays enabled.
9. `sender->getTag()` (line 716). `sender` is a `CCObject*`, and in cocos2d 2.x `getTag` belongs to `CCNode`. The cocos2d headers are not in the repo, so this comes from knowledge of the API and is not checked here.
10. `cellPerformedAction` (line 720) is not declared in `TableViewCellDelegate` (issue 18).
11. `ButtonSprite::create` with eight arguments (lines 152, 177, 189, 201, 213, 631) and `FLAlertLayer::create` with six (lines 729–736). Issue 16.

*High, logic as reconstructed*
12. `loadFromLevel` dereferences `level` (line 51) with no null check.
13. `onViewProfile` (lines 747–753) dereferences `m_level` with no check and reads only the raw account ID. The creator path (lines 229–234) falls back to `accountIDForUserID` when the raw ID is 0. A level whose account needs that lookup shows a live creator button that opens nothing.
14. `m_listType` and `m_compactView` are private with no setter in `LevelCell.h`. As shown, nothing can set them, so the compact layout (lines 86, 95, 256, 278, 320, 411, 537, 557) and the editor layout that needs `m_listType == 4` (lines 176, 716) cannot be reached from this file.
15. Shadowed members (issue 14, `.h` lines 34, 37, 38: `m_backgroundLayer`, `m_width`, `m_height`). `updateBGColor` (line 757) dereferences a null `m_backgroundLayer`, as reconstructed.

*Medium*
16. `updateCellMode` (line 764) dereferences `m_mainMenu`, which is null if the method is called before `loadFromLevel`.
17. `onClick` (line 726) dereferences `m_level` with no check.
18. `loadCustomLevelCell` (line 117) copies the whole level string just to test whether it is empty. On large levels that costs time for nothing; a reference would do.
19. The View button, time, length and song layout is written twice, once in `loadCustomLevelCell` and once in `loadLocalLevelCell`. Each copy can drift from the other.

*Low*
20. `loadCustomLevelCell` runs about 500 lines. The `random - seed` obfuscation subtraction repeats about twenty times inline. One accessor would remove the repetition.
21. Magic numbers: `22` as the game-version cutoff (lines 128, 726), `5` as the moon length (line 353), `40000` as the object-count threshold (line 579), and label widths and scales throughout.
22. `xOffset` (line 581) is declared and never used.
23. `labelOffset` (lines 452–457) is computed, set to the same value again, and never read.
24. `m_cellDrawn` is read in `draw()` (line 35) but never set to true anywhere in this file, so the draw path always runs.
25. `m_unkFloat` (`.h` line 42) is never used.
26. `delete cell` after a failed `init()` (line 20). Cocos objects are normally released, not deleted. This is safe only because `cell` was never autoreleased.
27. `init()` (lines 24–32) repeats the member default initializers from the header.
28. `updateCellMode` relies on tags 0–4, which must match the tags set at lines 165, 185, 197, 209 and 221. The coupling is implicit.

*Verified:* `CCMenuItemToggler::create` with four arguments (line 66) and `toggle(bool)` (line 73) match their declarations. `CCMenuItemSpriteExtra::create` with four arguments (lines 157, 179, 191, 203, 215, 248, 632) matches. `getSongName()` returns `std::string` (`GJGameLevel.h:47`), and `lengthKeyToString(int)` is static (`GJGameLevel.h:51`). `ProfilePage::create(int, bool)` (line 750) matches.

**Integrity.** Three cells in this batch (`GJUserCell`, `LevelCell` and `GJScoreCell`) call a `GameLevelManager` that is missing from the repo, so their calls cannot be checked here (issue 15). The `GJUserScore` field checks above come from `Models/GJUserScore.h`. `GJScoreCell`'s member `m_leaderboardStat` is the only undeclared field found in that file.

---

## Tracker

---

## Tracker

- **Progress:** `[45 / 1219 files audited]`
- **Completed directories:** `src/Audio` (14 of 14). Root complete. `src/Cells`: 28 of 46 (`AchievementCell`, `ArtistCell`, `CommentCell`, `CustomMusicCell`, `CustomSFXCell`, `CustomSongCell`, `GJLevelScoreCell`, `GJLocalLevelScoreCell`, `GJMessageCell`, `GJRequestCell`, `GJScoreCell`, `GJUserCell`, `GameCell`, `LevelCell`, .h and .cpp).
- **Next queued batch:** `src/Cells/LevelListCell`, `ListCell`, `MapPackCell` and `OptionsCell` (.h and .cpp), 8 files, manifest lines 46–53 (checked against `/home/claude/iartie/manifest.txt`).
