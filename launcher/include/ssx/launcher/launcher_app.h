#pragma once

#include "ssx/install/identify.h"
#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/launcher/install_controller.h"
#include "ssx/launcher/launcher_screen.h"
#include "ssx/launcher/leaderboard_screen.h"
#include "ssx/launcher/replay_screen.h"
#include "ssx/launcher/mod_download_screen.h"
#include "ssx/launcher/workshop_screen.h"
#include "ssx/launcher/online_screen.h"
#include "ssx/launcher/memory_card_screen.h"
#include "ssx/launcher/mod_library.h"
#include "ssx/launcher/outfit_screen.h"
#include "ssx/launcher/character_creator.h"
#include "ssx/launcher/outfit_studio.h"
#include "ssx/launcher/paint_screen.h"
#include "ssx/launcher/race_info.h"
#include "ssx/launcher/server_screen.h"
#include "ssx/launcher/settings.h"
#include "ssx/launcher/settings_screen.h"
#include "ssx/launcher/style.h"
#include "ssx/launcher/vote_reveal.h"

#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <string>
#include <unordered_map>
#include <vector>

namespace ssx::launcher {

// BrowseForExtras: the same as BrowseForImage, for a disc of another console (Install Extras).
// BrowseForImage: the player asked to pick a disc image; the app opens the system file
// dialog and passes the result to OnFileChosen (or calls OnFilePickerUnavailable).
// BrowseForMods: the same for mods, several at once.
// StartEvent: an SSX Online event on AppResult::courseId, ridden as characterId.
// HostParty, JoinParty (at the settings' joinAddress), LeaveParty: an online party, which the app tells of through SetParty.
// StartParty: the host's, for everybody in it.
// OpenOutfits: the player wants to dress characterId; the app answers with OpenOutfits or OnNoOutfits.
// OpenStudio: they want to make characterId (`name`) an outfit; it answers with OpenStudio or OnNoStudio. BrowseForPicture,
// PaintTexture, ExportSheet, ExportTexture, ResetTexture (AppResult::row), ChooseClothes (answered with OpenClothes) and FinalizeOutfit are what is asked for in there.
enum class AppAction { None, Quit, Play, BrowseForImage, BrowseForExtras, BrowseForMods, StartEvent, HostParty, JoinParty, LeaveParty, StartParty, WatchParty, RemovePlayer, ReportPicture, ReportChat, HidePicture, OrderParty, CloseParty, OpenOutfits, OpenStudio, BrowseForPicture, PaintTexture, ExportSheet, ExportTexture, ResetTexture, ChooseClothes, FinalizeOutfit, OpenDiscord, CheckForUpdate, OpenLink, WatchRun, ValidateRun, ExportGhost, RemoveGhost, RemoveRun, FetchGhost, WatchReplay, KeepReplay, RemoveReplay, Server, MakeCharacter, DressPiece, PaintPiece, SaveCharacter, RemoveCharacter };

// MakeCharacter: the player wants to change the character of theirs with characterId, or make a new one (empty); the app answers with
// OpenCreator or OnNoStudio. DressPiece and PaintPiece (AppResult::row; answered with OpenClothes and OpenStudio) and SaveCharacter are what is asked for in there.

// What the in-game menu asked for (LauncherApp::UpdateGameMenu).
enum class GameMenuAction { None, Resume, Restart, Quit };

// One of a running game's cheats or test tools, as its module lists them (the launcher never names them itself).
struct GameCheat {
  std::string key;
  std::string label;
  std::string note;
  bool toggle = false;  // else a choice when it has any, else an action
  bool on = false;      // a toggle's value
  std::vector<std::string> choices = {};
  int choice = 0;       // the one in force
  std::string category = {};  // heading it is listed under; cheats of one category come together
};

// A newer SSX Universe, for the player to say whether they want it now.
struct UpdateOffer {
  std::string version, running;       // the new one and this one
  std::string about;                  // its date and size
  std::string notes;                  // what is new, in lines of plain text
  std::vector<std::string> rebuilds;  // names of the installed games that will be made ready anew after it
};

// What else a running game's menu has.
struct GameMenuExtras {
  std::vector<std::pair<std::string, std::string>> rows;  // the game's own (key, label), after Settings; pressing one resumes
  std::string gameId;       // whose options Settings shows first; empty: the page it was last on
  std::string playedAs;     // in SSX Online: the game it is played as, whose category there gets the focus
  std::string onRow;        // the key of one of `rows` to start on instead
  std::pair<std::string, std::string> last;  // one more such row, above Quit: it ends something
  std::string lastTitle, lastAsks;  // what is asked before it does, if anything; its button says what the row does
  std::string resume = "Resume", quit = "Quit";  // what those rows say
  std::string quitAsks;       // what quitting brings about, if it is to be pressed twice
  bool onSettings = false;  // starts on Settings rather than on Resume: the player asked for the game's options
};

// Who joined the host in the lobby, for an event on one screen.
struct LocalGuest {
  ui::InputSource source = ui::kNoInputSource;  // the controller they hold
  std::string characterId;
  std::optional<std::string> outfit;  // what they put on them, if anything
};

struct AppResult {
  AppAction action = AppAction::None;
  int entryIndex = -1;
  std::string courseId = {};  // StartEvent
  std::string gameId = {};    // StartEvent: the game it is played as
  std::string characterId = {};  // StartEvent, OpenOutfits: empty for whoever the event's game has for that
  int opponents = 0;             // StartEvent: computer riders
  std::vector<LocalGuest> guests = {};  // StartEvent
  int seat = 0;                  // OpenOutfits: whose of the lobby's
  int row = 0;                   // of the studio's textures
  EventType eventType = EventType::Race;  // StartEvent
  std::map<std::string, std::string> choices = {};  // StartEvent: of the game's event options
  std::string ghost = {};    // StartEvent: the file of the run to race against; empty for none. WatchRun, ValidateRun, ExportGhost, RemoveGhost: which
  LeaderboardRun run = {};   // FetchGhost, RemoveRun: one of the player's own, whose result goes too, also from the server
  std::string name = {};     // ExportGhost: what to call the file
  bool raceBest = false;     // StartEvent: always against the best run, so also against one from this event
  bool anyway = false;    // StartParty: though not everybody is ready
  int slot = 0;           // RemovePlayer: whom, by PartyPlayer::slot; ReportPicture, ReportChat: which, by its number in the PartyView; and `name`
  std::string order = {};  // OrderParty: LobbyResult::order, with courseId and eventType
  std::string link = {};  // OpenLink: a page for the system's browser
  std::string address = {};  // JoinParty: of a room that was picked from the list; empty for the one in the settings
  ServerResult server = {};  // Server: what the player wants of the official one
};

// The whole launcher: the main screen, the settings screen, install dialogs and the shared
// settings. The app owns the window and device and applies settings changes it sees here.
class LauncherApp {
public:
  // `settingsPath` empty disables saving (tests, scripted screenshots). `installer` may be
  // null, in which case nothing can be installed.
  LauncherApp(std::vector<GameEntry> entries, ui::Theme theme, Settings settings, SettingsEnvironment env,
              std::string settingsPath, InstallController* installer = nullptr);

  AppResult Update(ui::Context& ui, render::Canvas& canvas);
  // The folder of the launcher style in use, for its sounds (empty: the launcher's own look).
  const std::string& StyleDir() const { return styleDir_; }
  const ui::Theme& CurrentTheme() const { return theme_; }
  // The folders of all styles there are, each with a number that changes when its files do.
  std::vector<std::pair<std::string, u64>> Styles() const {
    std::vector<std::pair<std::string, u64>> all;
    for (const StyleSource& s : styleSources_) {
      if (!s.name.empty()) all.emplace_back(s.dir, s.stamp);
    }
    return all;
  }
  // Another number for the same StyleDir: its files changed.
  int StyleRevision() const {
    const auto kept = styles_.find(styleDir_);
    return kept == styles_.end() ? 0 : kept->second.revision;
  }
  // The folder with the player's own styles, one folder each (docs/launcher-styles.md). Empty: none.
  void SetOwnStylesDir(std::string dir) {
    ownStylesDir_ = std::move(dir);
    settingsScreen_.SetOwnStylesDir(ownStylesDir_);
  }

  // A file was dragged onto the window (or passed with --install).
  void OnFileDropped(const std::string& path);
  // The file dialog opened for BrowseForImage closed. Empty `path` = cancelled: the install
  // dialog stays open so the player can try another way.
  void OnFileChosen(const std::string& path);
  // The system could not show a file dialog.
  void OnFilePickerUnavailable();

  const Settings& GetSettings() const { return settings_; }
  // Display > Show FPS counter, for the app's F3 key. The app draws the counter itself, over a running game too.
  void SetShowFps(bool show) { settings_.graphics.showFps = show; }
  // A notice of something that happened: a short title and what it is about, shown for a few seconds in the launcher, over
  // a game and in SSX Online (DrawNotices). Everything that pops up by itself and needs no answer is one of these. The
  // same one again takes the place of the first. `now` is in seconds.
  void Note(const std::string& title, const std::string& text, double now);
  // That a controller was connected or disconnected, with its name.
  void NoteController(const std::string& name, bool connected, double now);
  // Draws the notices still showing, bottom left in a picture of `size`, in the current style. False when there are none,
  // so a game's picture needs no overlay for them.
  bool DrawNotices(render::Canvas& canvas, Vec2 size, double now);
  bool HasNotices(double now) const;
  // Over everything: that whoever has gone away leaves the party in `seconds`, unless they press something.
  void DrawStillThere(render::Canvas& canvas, Vec2 size, int seconds, double now);
  // F11: windowed to borderless full screen and back, saved as Display > Window mode is.
  void ToggleFullScreen() {
    settings_.display.mode = settings_.display.mode == platform::WindowMode::Windowed ? platform::WindowMode::Borderless
                                                                                       : platform::WindowMode::Windowed;
  }
  // A game has started: the style can follow it (kLastGameStyle), also at the next start.
  // What starts now (a game's id, or kOnlineMods) does so with the mods that are on. Once they are others, the in-game menu offers to
  // start it again, which comes back as GameMenuAction::Restart.
  void NoteModsUsed(const std::string& gameId) { modsUsed_ = {gameId, ModsOn(gameId)}; }
  bool ModsChanged() const;
  void NoteGameLaunched(const std::string& gameId) {
    settings_.lastGame = gameId;
    SelectGame(gameId);  // the one the menus are on when it ends, also if it was started by the command line
    previewOn_.reset();
    SaveIfChanged();
  }
  Settings& MutableSettings() { return settings_; }
  bool InSettings() const { return screen_ == Screen::Settings; }
  bool InOnline() const { return screen_ == Screen::Online; }
  bool InJoin() const { return screen_ == Screen::Join; }
  bool InLobby() const { return screen_ == Screen::Lobby; }
  void OpenSettings(SettingsPage page);
  // F1 or the Guide button on any of the launcher's screens: the settings, and again back to where they were opened.
  // Not while a dialog is open, a key is being chosen or text typed. Returns whether it did.
  bool ToggleSettings(ui::Context& ui);
  void OpenOnline();
  void LeaveParty();  // from its race: back to where it was found, Online Play or Direct Connect
  void EnterOnline();  // from the main screen: asks whoever isn't signed in, once while the program runs
  // Single Event's lobby, with the installed games.
  void OpenSingleEvent();
  // The outfit screen, over the lobby. `outfits` has to be there for as long as InOutfits says so.
  void OpenOutfits(OutfitSource& outfits, int seat = 0);
  // The memory cards (the button beside Settings on the main screen). The app reads the games' saves through `source`,
  // again after each copy or delete.
  void SetSaveSource(std::function<std::vector<SaveShelf>()> source) { saveSource_ = std::move(source); }
  void OpenMemoryCards();
  // Install Extras: which discs of other consoles have something for the games, from their importers (GameImporter::Extras).
  void OpenExtras();
  void OpenExtraInfo(int row);  // what one of them brings; closing it goes back to the list
  void OpenWorkshop(WorkshopPage page = WorkshopPage::Mods);
  // The settings page can switch mods; the Workshop can't be opened over a game.
  void GiveSettingsMods(bool inGame);
  void TakeSettingsMods();
  std::vector<std::string> ModsOn(const std::string& gameId) const;  // in their order
  bool RestartsForMods() const { return ModsChanged() && (gameMenuRestart_ || modsUsed_.first != kOnlineMods); }  // not a party's race
  void LookAtMods();  // has the library read them, and get texture packs ready
  WorkshopScreen& WorkshopUi() { return workshop_; }
  // The game whose types of boards are on the screen, for WorkshopScreen::SetBoardPictures; empty while none are.
  std::string BoardsShown() const { return screen_ == Screen::Workshop && workshop_.Page() == WorkshopPage::Boards ? workshop_.GameId() : std::string(); }
  // A window for as long as something takes before a game can start; the player can call it off (WaitCancelled).
  void ShowWait(std::string title, std::string line);
  void EndWait();
  // Asks once the main screen is there with nothing over it. The answer is there once; closing it is a no.
  void OfferUpdate(UpdateOffer offer) { updateOffer_ = std::move(offer); }
  void SetUpdateButton(UpdateButton button) { main_.SetUpdateButton(button); }
  // Whether the player wants it, once they said: on the notice, or later with the button.
  std::optional<bool> TakeUpdateAnswer() { return std::exchange(updateAnswer_, std::nullopt); }
  bool TakeWaitCancelled() { return std::exchange(waitCancelled_, false); }  // ask before ShowWait, which would open it again
  // With `copy`, a button copies that (TakeCopied).
  void OpenMessage(std::string title, std::vector<std::string> lines, ui::WidgetId returnFocus = ui::kNoWidget, std::string copy = {});
  // Asks something that comes up by itself, once nothing else is open (DialogOpen): the button that has the focus is the
  // one that changes nothing, unless `yesFirst`. The answer is there once, with `key`; closing it is a no.
  void Ask(std::string key, std::string title, std::vector<std::string> lines, std::string yes, std::string no, ui::WidgetId returnFocus, bool yesFirst = false);
  std::optional<std::pair<std::string, bool>> TakeAnswer() { return std::exchange(answer_, std::nullopt); }
  std::string TakeCopied() { return std::exchange(copied_, {}); }  // text for the clipboard; empty: none
  void SetModLibrary(std::unique_ptr<ModLibrary> mods) { modLibrary_ = std::move(mods); }
  // Where the Workshop's Download mods gets them from. Nobody is asked for anything before the player opens that.
  void SetModDownloads(std::unique_ptr<ModDownloads> downloads) { modDownloads_ = std::move(downloads); }
  void OpenModDownloads();
  // The player's choice of button pictures, for the screens with prompts. They have to outlive the launcher.
  void SetButtons(render::ButtonImages* buttons) { memoryCards_.SetButtons(buttons); }
  bool InMemoryCards() const { return screen_ == Screen::MemoryCards; }
  void CloseOutfits();  // back in the lobby
  // The Outfit Studio, over the Workshop or the Character Creator. `studio` has to be there for as long as InStudio says so.
  void OpenStudio(StudioSource& studio);
  bool InStudio() const { return studio_ != nullptr; }
  // What was made there for a character in the creator, once it is among the mods and switched on: the id of its mod, or empty.
  std::string TakePainted() { return std::exchange(painted_, {}); }
  // The Character Creator, over the Workshop. `creator` has to be there for as long as InCreator says so.
  void OpenCreator(CreatorSource& creator);
  bool InCreator() const { return creator_ != nullptr; }
  void OnCharacterSaved(const std::string& characterId);  // which closes it; empty if that couldn't be
  // The characters the player made, with whole paths of their pictures, for the Workshop and the lobbies.
  void SetMadeCharacters(std::vector<LobbyCharacter> made);
  // Over either, to choose the piece of clothing that is painted, or what a piece's rider wears: the outfit screen, with InOutfits as from the lobby.
  void OpenClothes(OutfitSource& clothes);
  void OnNoStudio(const std::string& reason);
  // A picture was picked, or dropped on the window, for one of the textures there; the app hands it on.
  std::optional<std::pair<int, std::string>> TakePicture() { return std::exchange(picture_, std::nullopt); }
  void OnPictureRefused(int row, std::vector<std::string> why);
  // The outfit is a mod now, which is added to the others and switched on, and the studio closes.
  // `replace`: it is a mod that was there, with more in it.
  void OnOutfitMade(const std::string& path, const std::string& gameId, const std::string& id, bool replace = false);
  const std::vector<WorkshopMod>& FoundMods() const { return foundMods_; }
  bool InOutfits() const { return outfits_ != nullptr; }
  // An event is being set up, also while the outfits, the leaderboards or the settings are over its lobby.
  bool LobbyOpen() const { return Under() == Screen::Lobby || Under() == Screen::Outfit || (Under() == Screen::Leaderboards && boardsOverLobby_); }
  // There is nothing to choose for this character, with the reason.
  void OnNoOutfits(const std::string& reason);
  // Back in the lobby after its event could not start, with the reason.
  void OnEventFailed(const std::string& reason);
  // Back in the lobby after its event.
  void OnEventEnded();
  // The online party there is, every frame. Direct Connect's screens follow it.
  void SetParty(PartyView party) { party_ = std::move(party); }
  // How a party that is created on the official server begins.
  void SetServerRoom(bool listed, int most) { serverRoom_ = {listed, most}; }
  // Asks, once the lobby shows, whether the best runs go to the server's leaderboards (OnlineSettings::sendRuns).
  void AskSendRuns() { askSendRuns_ = true; }
  // What the player said in a party's lobby since, to be sent.
  void StopTyping(ui::Context& ui) { lobby_.StopTyping(ui); }  // a race takes over from the lobby
  std::vector<std::string> TakeSaid() { return lobby_.TakeSaid(); }
  // What the player said to PartyView::askSharing, once.
  std::optional<bool> TakeShareAnswer() { return std::exchange(shareAnswer_, std::nullopt); }
  // It couldn't be hosted or joined, or is over, with the reason.
  void OnPartyClosed(const std::string& title, const std::string& reason);
  // The pictures for the line at the bottom of every screen that says what the buttons do; null: no such line. They are
  // always of a set that has pictures (never Original), and have to outlive this.
  void SetHintButtons(render::ButtonImages* buttons) { hintButtons_ = buttons; }
  void SetGuestButtons(render::ButtonImages* buttons) { lobby_.SetGuestButtons(buttons); }  // a controller's, whatever the first player uses
  void OpenDirectConnect();  // its first screen: host a party, or join one by address
  void OpenOnlinePlay();     // the official server's screen
  bool InServer() const { return screen_ == Screen::Server; }
  // How the official server is doing, and what it lists.
  void SetRooms(std::vector<ListedRoom> rooms) { rooms_ = std::move(rooms); }  // public ones on this network
  void SetServer(ServerView server) { server_ = std::move(server); }
  ServerScreen& ServerUi() { return serverScreen_; }
  // Maps and characters the game modules supply for events; others get stand-ins.
  void SetEventLists(std::vector<GameEventLists> lists);
  // This machine's best runs, for the leaderboards.
  // Those with a ghost can be raced against from the lobby.
  void SetLeaderboards(std::vector<LeaderboardRun> runs);
  // What became of a ghost that the leaderboards asked to export, and of a file that was dropped on the window. Empty: it failed.
  void OnGhostExported(const std::string& path);
  void OnRunValidated(bool holds, std::vector<std::string> lines, bool unknown = false);  // `unknown`: it doesn't hold, but may be honest  // what came of ValidateRun
  // The ghost of a run that is only on the server is in this file now, and among those of SetLeaderboards (FetchGhost); or why not.
  void OnGhostFetched(const std::string& file, const std::string& problem);
  void OnRunUnavailable(const std::string& reason);  // WatchRun, ValidateRun
  void OnGhostAdded(const LeaderboardRun* run, const std::string& error);  // null: it isn't one
  // The leaderboards, from SSX Online's menu, or over the lobby, there on its map and event.
  void OpenLeaderboards();
  bool InReplays() const { return screen_ == Screen::Replays; }
  ReplayScreen& ReplaysUi() { return replays_; }  // WatchReplay and the like have the file in AppResult::ghost
  bool InLeaderboards() const { return screen_ == Screen::Leaderboards; }
  LeaderboardScreen& LeaderboardsUi() { return leaderboards_; }
  // Each game's own options for the Settings > Games page, from the game modules.
  void SetOnlineControls(std::vector<GameOptionList> lists) { settingsScreen_.SetOnlineControls(std::move(lists)); }
  void SetOnlineLooks(std::vector<GameOptionList> lists) { settingsScreen_.SetOnlineLooks(std::move(lists)); }
  void SetGameOptions(std::vector<GameOptionList> lists) { settingsScreen_.SetGameOptions(std::move(lists)); }
  LauncherScreen& Main() { return main_; }
  // Lists or leaves out the games whose work hasn't begun, here and in the settings' game tabs. Only on the main
  // screen (the app's U key); returns whether it did.
  bool ToggleUnstartedGames();
  SettingsScreen& SettingsUi() { return settingsScreen_; }
  JoinScreen& JoinUi() { return join_; }
  EventLobbyScreen& LobbyUi() { return lobby_; }
  // Controllers that belong to one player right now (lobby guests); the app's input mapper
  // routes their presses to InputFrame::claimedNav.
  // Who is dressed drives the outfit screen with theirs, beside the host.
  std::vector<ui::InputSource> ClaimedSources() const;
  void DropGuest(ui::InputSource source) { lobby_.DropGuest(source); }  // that controller is gone
  bool DialogOpen() const { return dialog_.kind != DialogKind::None; }

  // The menu over a running game (F1): Resume, Settings (the launcher's own settings screen) and Quit, drawn over
  // the game's picture. Open it, then call UpdateGameMenu each frame until it returns Resume, Restart or Quit.
  // canRestart: what runs can be started over (an SSX Online race), which gives the menu a row for it.
  // cheats: the game's Cheats page (none: no Cheats row). Changes the player makes come back from TakeCheatChanges.
  // `note` is under the name: whether what runs stands still. A row of `extras` that was pressed comes back from
  // TakeCheatChanges as well, with 1.
  void OpenGameMenu(std::string gameName, std::vector<GameCheat> cheats = {}, bool canRestart = false, std::string note = "Paused",
                    GameMenuExtras extras = {});
  std::vector<std::pair<std::string, int>> TakeCheatChanges() { return std::move(cheatChanges_); }
  GameMenuAction UpdateGameMenu(ui::Context& ui, render::Canvas& canvas);
  // An SSX Online race under that menu, as it is now: shown beside it until the next OpenGameMenu.
  RaceInfo Named(RaceInfo race) const;  // with the names of what it only has ids of
  void SetRaceInfo(RaceInfo race) { raceInfo_ = Named(std::move(race)); }
  // The same over the race itself, in the middle of the picture.
  void DrawRace(render::Canvas& canvas, Vec2 size, RaceInfo race, double now);
  // A whole screen that only says what is being waited for, in the look of the screen that started it.
  void DrawLoading(ui::Context& ui, render::Canvas& canvas, const std::string& text);
  // What came of the vote that a party's race is from, shown on that screen; an empty one takes it away. The race should
  // wait until it has been seen.
  void ShowVote(const VoteResult& vote);
  bool VoteRunning() const { return vote_.Running(); }
  bool VoteTurning() const { return vote_.Turning(); }
  VoteReveal::Heard TakeVoteHeard() { return vote_.TakeHeard(); }
  bool InGameMenuSettings() const { return gameMenuSettings_; }

  // Writes the settings file if anything changed since the last save. Returns true if written.
  bool SaveIfChanged();
  void FillLobby();  // with what is installed, and the character chosen last

private:
  AppResult UpdateScreens(ui::Context& ui, render::Canvas& canvas);
  GameMenuAction UpdateGameMenuScreens(ui::Context& ui, render::Canvas& canvas);

  enum class DialogKind { None, AddGame, Extras, ExtraInfo, ConfirmInstall, CancelInstall, ConfirmUninstall, ConfirmClearImage, Message, LeaveParty, StartAnyway, ReplaceMod, LeavePaint, LeaveCreator, ShareOutfits, SendRuns, SignInOrNot, RemovePlayer, ReportPicture, ReportChat, CloseParty, JoinDirect, Update, Wait, SignOutEverywhere, DeleteAccount, DeleteRun, EndEvent, Question };
  std::string copied_;
  std::optional<std::pair<std::string, bool>> answer_;  // Question
  LeaderboardRun deleteRun_;  // the one that the dialog is about
  bool endsEvent_ = false;    // the same, for the in-game menu's last row
  bool deletes_ = false;      // the player said yes to it
  struct Dialog {
    DialogKind kind = DialogKind::None;
    std::string title;
    std::vector<std::string> lines;
    std::string notes;  // wrapped under the lines, and scrolled when they are long
    struct Extra {
      std::string gameId, game, what, mod;
      std::vector<std::string> brings;
    };
    std::vector<Extra> extras;  // Extras: a row each, in place of notes
    int extra = -1, extrasScroll = 0;  // ExtraInfo: which row it is about, and how far the list was, to go back to
    int scroll = 0;     // how far, in units of the layout
    ui::WidgetId lastFocus = ui::kNoWidget;  // Extras: the row in focus is kept in view
    std::string copy;   // Message: what its button copies
    bool copied = false;
    std::string gameId;
    install::IdentifyResult identify;
    std::string sourcePath;
    bool sourceIsDevice = false;
    std::string sourceName;
    std::string key, yes, no;  // Question: what it is about, and its buttons
    bool yesFirst = false;
    int slot = 0;  // RemovePlayer: whom, whose name is sourceName
  };

  void OnInstallPressed(int entryIndex);
  void UpdateMods(ui::Context& ui);
  void UpdateModDownloads(ui::Context& ui);
  void OnModDownloadAsked(ui::Context& ui, const ModDownloadScreen::Asked& asked);
  void CloseStudio(ui::Context* ui);  // back in the Workshop, with `ui` on the rider it was for
  void CloseCreator(ui::Context* ui);
  LobbyContent Content() const;  // what the installed games have, and the player's own characters
  void SaveCharacterAsked(AppResult& result);
  void FinalizeAsked(AppResult& result);
  void OnPaintAsked(PaintScreen::Ask asked, AppResult& result);
  void LeavePaint(bool save);
  bool SavePainted();  // and says so, or why not
  void ListMods();
  void SwitchMod(const std::string& gameId, const std::string& id, bool on);
  void AddMod(const std::string& path);  // as the player has them, in the Workshop
  void OnWorkshopAsked(const WorkshopScreen::Asked& asked);
  void OpenDeleteRun(const LeaderboardRun& run, ui::WidgetId returnFocus);
  void CloseLeaderboards();  // to where they were opened
  void OnOnlineModeChosen(OnlineMode mode);
  void OnServerChoice(ui::Context& ui, const ServerResult& choice);
  // SSX Online has nothing to show without a game: back to the main screen, saying so.
  void LeaveOnlineWithoutGames();
  void OpenSendRuns(ui::WidgetId returnTo);  // the question whether best runs go to the leaderboards
  bool AsksSignIn() const;  // there is a server, and they aren't signed in
  void LeaveSettings(ui::Context& ui);
  void NoteEvent();  // that what the lobby has selected is being played
  void OnRunAsked(const LeaderboardScreen::Asked& asked, AppResult& result);
  void OpenConfirm(const install::IdentifyResult& identify, const std::string& sourcePath, bool sourceIsDevice,
                   const std::string& sourceName);
  void OpenConfirmUninstall(const std::string& gameId);
  void OnExtrasDisc(const install::ConsoleDisc& disc, const std::string& path);
  void OpenConfirmClearImage(const std::string& gameId);
  void OpenUpdate();
  void CloseDialog();
  void DrawDialog(ui::Context& ui, render::Canvas& canvas);
  void DrawSettingsHints(ui::Context& ui, render::Canvas& canvas);
  void DrawScreenHints(ui::Context& ui, render::Canvas& canvas);
  void SelectGame(const std::string& gameId);

  // Takes the look chosen in Settings > Launcher and lists those there are.
  // `look`: also for files changed by hand, which may only be while nothing of the style is drawn in this frame yet.
  void RefreshStyle(render::Canvas& canvas, double now, bool look);

  ui::Theme theme_;
  struct Notice {
    std::string title, name;
    double shown = 0.0;
  };
  std::vector<Notice> notices_;
  enum class Screen { Main, Settings, Online, Server, Join, Lobby, Outfit, MemoryCards, Leaderboards, Replays, Workshop, Downloads, Studio, Creator, Clothes };
  ui::Theme baseTheme_;                              // the launcher's own look
  struct KeptStyle {
    LoadedStyle style;
    u64 stamp = 0;  // of the files it was read from
    int revision = 0;  // counts its readings
    bool usable = false;
  };
  std::unordered_map<std::string, KeptStyle> styles_;  // loaded so far, by folder
  std::string styleDir_;                               // the one in use
  // The style to show where the player is now. With kLastGameStyle the main screen has the look of the game they are on, until
  // they go elsewhere without playing it, and with Settings::matchOnlineGame SSX Online's have that of the game picked there.
  std::string WantedStyle() const;
  // That, once they have stayed on it a moment.
  const std::string& SettledStyle(double now);
  std::string preview_, previewNext_;
  double previewSince_ = 0.0;
  std::optional<Screen> previewOn_;  // the screen that is of; none before the first look
  struct StyleSource {
    std::string id, dir, name;  // `id` as in the settings; the name is empty while it can't be read
    u64 stamp = 0;
  };
  std::vector<StyleSource> styleSources_;  // those there are: the games' and the player's own
  std::string styleInstalls_;              // the installs that was made from
  std::string ownStylesDir_;
  double styleLooked_ = -1.0e9;
  LauncherScreen main_;
  SettingsScreen settingsScreen_;
  OnlineScreen online_;
  JoinScreen join_;
  ServerScreen serverScreen_;
  ServerView server_;
  std::vector<ListedRoom> rooms_;
  bool askSendRuns_ = false;
  bool askSignIn_ = false, askedSignIn_ = false;
  std::optional<ServerResult> askServer_;  // the player said yes to it
  bool answeredDirect_ = false;  // whether to join a direct room; what is known of the server is a frame old
  float previewSignIn_ = 0.0f;  // seconds the server's preview has been signing in
  EventLobbyScreen lobby_;
  OutfitScreen outfit_;
  MemoryCardScreen memoryCards_;
  LeaderboardScreen leaderboards_;
  LeaderboardScreen::Asked fetching_, fetched_;  // what to do with a run once its ghost has come, and has
  ReplayScreen replays_;
  WorkshopScreen workshop_;
  ModDownloadScreen modDownload_;
  OutfitStudioScreen studioScreen_;
  PaintScreen paintScreen_;  // over it while the studio has a sheet
  bool painting_ = false;
  StudioSource* studio_ = nullptr;
  CharacterCreatorScreen creatorScreen_;
  CreatorSource* creator_ = nullptr;
  std::vector<LobbyCharacter> made_;
  std::optional<std::string> make_;  // the character to open it for, reported at the end of Update
  std::string removeCharacter_;       // likewise
  bool saveCharacter_ = false;        // likewise, and leave
  Screen clothesOver_ = Screen::Studio;
  Screen studioOver_ = Screen::Workshop;
  bool paintsPiece_ = false;  // newOutfit_ is for the creator
  std::string painted_;
  int studioAsked_ = 0;  // the texture that a picture is picked for
  std::string dress_, dressName_;                 // for whom one is to be opened
  std::optional<std::pair<int, std::string>> picture_;
  std::pair<std::string, std::string> newOutfit_;  // game and id, to be switched on once it is listed
  bool waitCancelled_ = false;
  std::unique_ptr<ModLibrary> modLibrary_;
  std::unique_ptr<ModDownloads> modDownloads_;
  std::vector<std::string> downloaded_;  // zips that were handed to the library and aren't in it yet
  std::vector<WorkshopMod> foundMods_;              // as they are in the folders, before the player's order
  bool modsNew_ = false;                            // since they were listed last
  bool forgetModPictures_ = false;
  double modsLooked_ = -10.0;                       // when the folders were last looked at
  std::string extraAsked_;  // the file that was last given to Install Extras as a texture pack
  std::pair<std::string, std::string> extraAdded_;  // and its game and id, to be switched on once it is listed
  std::pair<std::string, std::string> modAdded_;    // game and id, to be shown once it is listed
  render::ButtonImages* hintButtons_ = nullptr;
  bool boardsOverLobby_ = false;  // else they were opened from SSX Online's menu
  std::function<std::vector<SaveShelf>()> saveSource_;
  OutfitSource* outfits_ = nullptr;
  int outfitSeat_ = 0;  // whose they are, in the lobby
  PartyView party_;
  std::pair<bool, int> serverRoom_{false, kUsualRoomPlayers};
  bool lobbyOnServer_ = false;  // the lobby's party goes through the official server
  std::optional<bool> shareAnswer_;
  std::optional<UpdateOffer> updateOffer_;  // not asked yet
  std::optional<bool> updateAnswer_;
  bool startParty_ = false;  // with those who aren't ready, or without those who can't play: reported likewise
  bool closeParty_ = false;
  std::vector<PartyView::Seat> InParty() const;  // who can be removed
  int removePlayer_ = 0;    // reported likewise: whom, by their slot
  std::string removeName_;
  std::optional<int> report_;  // likewise: which picture
  std::optional<int> reportChat_;  // and which line
  bool leaveParty_ = false;  // reported as AppAction::LeaveParty at the end of Update
  std::vector<GameEventLists> eventLists_;
  Settings settings_;
  Settings saved_;
  std::string settingsPath_;
  InstallController* installer_;
  Dialog dialog_;
  bool focusDialog_ = false;
  bool browseForMods_ = false;    // the same for BrowseForMods
  std::vector<ModLibrary::Done> modsWaiting_;  // to be told of once the dialog that is open closes
  bool browseRequested_ = false;  // reported as AppAction::BrowseForImage at the end of Update
  Screen screen_ = Screen::Main;
  Screen settingsFrom_ = Screen::Main;               // where the settings were opened, and what had the focus there
  ui::WidgetId settingsFocus_ = ui::kNoWidget;
  Screen Under() const { return screen_ == Screen::Settings ? settingsFrom_ : screen_; }
  bool focusOnEnter_ = false;
  bool joinFromServer_ = false;  // Direct Connect was opened from the official server's screen
  bool focusStart_ = false;  // the lobby's Start, where the player came from
  ui::WidgetId dialogReturnFocus_ = ui::kNoWidget;  // where focus goes when a dialog closes
  std::string gameMenuName_;
  std::string gameMenuNote_;
  GameMenuExtras gameMenuExtras_;
  std::pair<std::string, std::vector<std::string>> modsUsed_;  // by what runs, or ran last
  bool modsLookedAt_ = false;          // the library was asked for them once
  bool workshopFromSettings_ = false;  // where leaving it goes
  bool quitAsked_ = false;  // Quit was pressed once (GameMenuExtras::quitAsks)
  std::optional<RaceInfo> raceInfo_;
  VoteReveal vote_;
  bool gameMenuSettings_ = false;  // the settings screen, opened from the in-game menu
  bool gameMenuFocus_ = false;     // focus Resume on the next frame
  bool gameMenuRestart_ = false;  // it has a row to start over
  float gameMenuBottom_ = 0.0f;    // where its rows end, in virtual units
  float gameMenuTime_ = 0.0f;      // since the menu opened
  std::vector<GameCheat> cheats_;
  std::vector<std::pair<std::string, int>> cheatChanges_;
  bool cheatsShown_ = false;       // the Cheats page beside the bar
  bool cheatsFocus_ = false;       // focus its first row on the next frame
  int cheatsScroll_ = 0;           // how far the page is scrolled (virtual units)
  ui::WidgetId cheatsLastFocus_ = ui::kNoWidget;
};

}  // namespace ssx::launcher
