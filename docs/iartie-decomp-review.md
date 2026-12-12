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

**[15 / 1219 files audited]**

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
  - Reads `GameManager::getGameVariable("0148")` for compact mode. This matches the declaration.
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

---

## Tracker

- **Progress:** `[15 / 1219 files audited]`
- **Completed directories:** none yet. Root complete. `src/Audio` has 4 of 14 files complete (`AudioAssetsBrowser`, `FMODAudioState`, `FMODLevelVisualizer`, `GJSongBrowser`) plus `MusicBrowser` and `SFXBrowser` (.h and .cpp each).
- **Next queued batch:** `src/Audio/FMODAudioEngine.h` and `src/Audio/FMODAudioEngine.cpp` (the .cpp is 44 KB, so it is read alone).
