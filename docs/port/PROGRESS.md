# Progress log

Newest first. Milestones are defined in `PLAN.md`, section 7.

## Authentication agent socket (2026-11-28)

The SSH agent was reached only through `SSH_AUTH_SOCK`, which the application started from
the desktop does not get from the user's shell (where agents such as Bitwarden's are often
exported). Preferences > Security > Authentication chooses the agent socket instead of
upstream's Pageant/OpenSSH choice (`AuthAgentCombo`): `SSH_AUTH_SOCK` of the environment
(the default), Bitwarden, or a custom socket.

- The configuration has `Security\AuthAgentSocket` (`TAppConfiguration::AuthAgentSocket`,
  the CLI reads it too, and `/rawconfig` sets it); empty is `SSH_AUTH_SOCK`. `~` and
  `%VARIABLES%` are expanded. A configured socket wins over the environment.
- PuTTY's `unix/agent-client.c` takes it through `set_auth_agent_socket`, under a mutex of its
  own: the configuration is created (and sets it) before PuTTY is initialized.
- Bitwarden is one of its known sockets, stored as such (`~/.bitwarden-ssh-agent.sock` of
  the native packages, Flatpak's in `~/.var/app/com.bitwarden.desktop/data`, Snap's in
  `~/snap/bitwarden/current`): the first one that exists, else the native one. The dialog
  warns when the socket does not exist (Bitwarden's agent is off by default).
- Tests: `PreferencesDialogTest.AuthenticationAgentSocket` (L3), `test_configured_agent_socket`
  of `test_cli_ssh.py` (L2, an agent of the test's own without `SSH_AUTH_SOCK`).

## Upstream merge: core 6.7.2 (2026-11-28)

`upstream-converted` converts upstream `ae30304af` (2026-11-26; 40 commits after `246bbd423`)
and is merged into `master`. The clone had neither the `upstream` remote nor the
`upstream-converted` branch; the branch was recreated at the previous conversion `794d21823`
(the second parent of the last merge), the remote as in `UPSTREAM.md`.

- Upstream raises the core to 6.7.2 (a development version, not released yet), so LinSCP is
  6.7.2.1. The readme's core badge says 6.7.2.
- The core receives upstream's fixes: URLs no longer load PuTTY settings and the custom GSSAPI
  library (Issue 2485, unsafe settings), the OpenSSH import of a cyclic `ProxyJump` and of
  `GSSAPIDelegateCredentials` (Issues 2494, 2493), a failed SCP upload (2492), a failed save of
  the configuration (2487, explicit `THierarchicalStorage::Flush` after every write; our own
  code writes only through the core's `DoSave`, and the debug check of a missing `Flush` in
  `~TIniFileStorage` is off without `_DEBUG`), and a double free in FileZilla.
- Upstream's new `TIniFileStorage::Flush` keeps the flushed contents in `FOriginal` and the
  destructor flushes last, so every INI storage leaked a `TStringList` (LeakSanitizer failed
  every test that saves the configuration): the destructor deletes it
  (`core/HierarchicalStorage.cpp`, `LinSCP:` edit).
- The prompt for a session URL with unsafe settings is a warning instead of a confirmation, as
  upstream's: in the Login dialog and when pasting a URL (`LoginDialog.cpp`,
  `ScpCommanderClipboard.cpp`).
- Upstream's other GUI changes (window placement on the work area, accessibility annotations of
  message boxes, dark mode column headers, Properties without themes) are VCL/Win32 only.
  Expat 2.11.0 arrives in `libs/expat`, which is not built (the system expat is used). The only
  conflict was `readme.md` (LinSCP's version kept). No form texts changed.
- With Qt 6.12.1 the timers of the L3 helpers `WhenModal` and `WhenPopup`
  (`tests/unit/qt/QtTestTools.h`) leaked: their `deleteLater` runs inside the modal loop, no
  event loop follows, and Qt no longer deletes such objects when the application ends
  (LeakSanitizer failed 41 dialog tests, before the merge too). The application owns them.

## Version numbering (2026-10-26)

LinSCP has its own version, `project(LinSCP VERSION ...)` in `CMakeLists.txt` (PLAN.md,
section 9), always in four parts X.Y.Z.N: X.Y.Z is the version of the core (`FileVersion` of
`source/WinSCP.cbproj`), N the number of LinSCP's release on that core, from 1. The first
release is 6.7.1.1. It replaces the tags `vX.Y.Z-N`, whose N was the release of the packages.
`cmake/LinSCPVersion.cmake` stops the configuration when the version is not of the core or has
no N, so a merge of upstream that changes the core's version sets X.Y.Z.1 in the merge commit
(`UPSTREAM.md`); the stale `0.1.0` of `project()` is gone.

- The version information of the executables (`source/linux`, `VersionBlock`) is X.Y.Z.N. The
  core shows the fourth part as a part of the version instead of a build number
  (`core/Configuration.cpp`, `GetFileVersion` and `GetVersionStr`, `LinSCP:` edits): About and
  `linscp-cli /help` show "Version 6.7.1.1 (Build 2026-10-26)", and the SSH client version,
  the HTTP user agent and the FTP CSID have it too. The configuration's compound version
  (`CompoundVersion`) stays the core's.
- Tags are `vX.Y.Z.N`, with `-R` for new packages of the same version (R is the packages'
  release, 1 when left out); `packaging/ci/version.sh` refuses a tag that is not the version
  of the checkout. The packages have LinSCP's version (`linscp_6.7.1.1-1~debian13`,
  `linscp-6.7.1.1-1-x86_64.pkg.tar.zst`); `packaging/arch/PKGBUILD` takes the version of the
  checkout; `smoke-test.sh` checks the exact version (`Version 6.7.1.1 (` is not 6.7.1.10).
- Tests: `ConfigurationTest.Version` (L1: the version, the version string, the compound
  version) and `SystemTest.VersionInformation`. Wrong versions (6.7.1, 6.7.1.0, 6.7.2.1)
  stop the configuration.

## OpenSSL 4 and Ubuntu 26.10 (2026-10-26)

LinSCP builds and works with OpenSSL 4 (Ubuntu 26.10 has 4.0), which makes `ASN1_STRING`
opaque and returns the names, their entries and the extensions of certificates as const. The
code uses only the APIs that OpenSSL 3 and 4 share (PLAN.md, section 9):

- neon's configuration (`source/libneon/include/neon-linux-config.h`) defines
  `HAVE_ASN1_TIME_TO_TM`, as neon's configure script does with OpenSSL 1.1.1 or later: the
  validity of certificates is converted by `ASN1_TIME_to_tm` instead of neon's own parser of
  the fields of `ASN1_TIME` (which also read a GeneralizedTime, the years from 2050, as a
  UTCTime).
- The FileZilla engine (`AsyncSslSocketLayer.cpp`) reads the validity through the accessors of
  `ASN1_STRING` and takes the names and extensions as const (`LinSCP:` edits).
- The L2 tests of FTPS and WebDAV over TLS check the validity of the VM's certificate that
  `linscp-cli` shows for an unknown certificate.

The release workflow builds the `.deb` of Ubuntu 26.10 again (`ubuntu26.10`, OpenSSL 4.0.3);
it ran green for all distributions on a test branch. Checked with OpenSSL 4.0.3 built locally
too: the build, all tests and the VM's tests pass.

## Arch Linux: pacman package and linscp-bin (2026-10-26)

The package of Arch Linux that the release workflow builds with the AUR's PKGBUILD
(`packaging/aur/linscp`) goes to the release as `linscp-X.Y.Z-N-x86_64.pkg.tar.zst`, to install
with `pacman -U`. The AUR gets a second package, `linscp-bin` (`packaging/aur/linscp-bin`),
which extracts that package (`provides` and `conflicts` `linscp`); the workflow pushes both to
the AUR with the same key. `packaging/ci/build-aur.sh` builds, installs and checks both
(`smoke-test.sh`), `linscp-bin` from the package just built, as it would be downloaded.

## Release packages (2026-10-26)

A published GitHub release gets its packages from `.github/workflows/release.yml` (PLAN.md,
section 9): the source tarball (`git archive`), from which every package is built in a
container of its distribution, `.deb` for Debian 13 and Ubuntu 26.04 (`packaging/debian`,
`dpkg-buildpackage`), `.rpm` for Fedora 43 and 44 and openSUSE Tumbleweed and Leap 16.0
(`packaging/rpm/linscp.spec`), an AppImage and a tarball of the same files (Ubuntu 24.04,
Qt 6.12 from `aqtinstall`, `linuxdeploy`; `linscp-cli` through a link of that name), and the
AUR's PKGBUILD and `.SRCINFO` (`packaging/aur`), built and pushed to the AUR when the secret
`AUR_SSH_PRIVATE_KEY` exists (the AUR's registration is closed for now, so the workflow skips
it with a notice). `packaging/ci/version.sh` takes the version from the tag (`vX.Y.Z`, the
core's, or `vX.Y.Z-N`) and refuses a tag that is not the core's version. Every package is
installed in its container and checked by `packaging/ci/smoke-test.sh`: `linscp-cli /help`
reports the version of a release build, and all libraries of the GUI are found. The workflow
ran green for all of them on a test branch.

- The distributions' compiler flags are used (hardening), with Clang and without their LTO
  flags (GCC's); `dh_dwz` is skipped (dwz does not know Clang's DWARF 5).
- The SVG plugins of Qt are a dependency (`qt6-svg-plugins`, `qt6-qtsvg`, `libQt6Svg6`), the
  Wayland platform plugin a recommendation; the Arch PKGBUILD depends on `qt6-wayland` now.
- The AppImage bundles Qt but not OpenSSL: a bundled `libcrypto` would look for the
  certificates where Ubuntu keeps them (`X509_STORE_set_default_paths`).
- On openSUSE, LibreSSL provides `pkgconfig(openssl)` too: the spec requires
  `libopenssl-devel`.
- A system expat older than 2.9.0 works: upstream's neon and the RTL's XML parser call the
  64-bit position functions of expat 2.9.0; neon's configuration
  (`source/libneon/include/neon-linux-config.h`) maps them to the former ones, which return the
  same 64-bit `XML_Size` on Linux, and the RTL's version check was off (2.7 instead of 2.9).
- Not Ubuntu 26.10 at first: OpenSSL 4 makes `ASN1_STRING` opaque, and
  `libs/neon/src/ne_openssl.c` reads its fields (built since, see "OpenSSL 4 and Ubuntu 26.10").

## Private local files (2026-10-26)

Upstream keeps its temporary directories and its configuration in Windows' folders of the
user. On Linux, `/tmp` is shared by all users and files get the permissions of the umask, so
other users of the computer could read the files downloaded for editing, drag and drop and
custom commands (`/tmp/scpNNNNN`, 0755), create those predictable directories first (and get
our files, or the edited ones replaced), and read `linscp.ini` (0644, with the passwords only
obfuscated without a master password). Now:

- The temporary directories are in a directory of the user's own, `$TMPDIR/linscp-UID`
  (`TAppConfiguration::EnsureTemporaryDirectory`): created 0700, or an existing one used only
  when it is the user's directory and not a link (made private when it is not), else an error.
  A `DDTemporaryDirectory` of the preferences is used as it is (the user's choice).
- Each `scp?????` directory is created by `TemporaryDir` at once, 0700, failing if it exists
  (`mkdir`), also in a shared `DDTemporaryDirectory`; the callers only make sure it exists.
- The cleanup of the temporary directories (`FindTemporaryFolders`) takes only directories of
  the user, not links.
- The directory of the default configuration file is 0700 and the INI file 0600: their
  group and other permissions are removed whenever a storage is created and once the
  configuration is saved (the core creates the file with the default permissions; a
  read-only file stays read-only).
- Recursive deletes do not follow links to directories (`core/Common.cpp`,
  `DoRecursiveDeleteFile`): the attributes of the RTL follow links, so a permanent delete of a
  local link to a directory, of a directory with such a link, or the cleanup of a temporary
  directory emptied the directory linked to.

Tests: `PrivateFilesTest`, `TemporaryFoldersTest` (L3), `CommonTest.RecursiveDeleteKeepsLinkedDirectories`
(L1), `test_gui.StartupTest.test_private_configuration` and the private copy of an edited file
in `test_gui_ssh` (L4).

Manual edits in upstream directories: `core/Common.cpp` (`DoRecursiveDeleteFile`).

## Rename to LinSCP (2026-10-25)

The project, called OpenSCP until now, is LinSCP (PLAN.md, section 9): the name in the texts
and the code, the binaries `linscp` and `linscp-cli`, the desktop file and the icon `linscp`,
the D-Bus service `org.linscp.LinSCP`, the configuration in `$XDG_CONFIG_HOME/linscp/linscp.ini`,
the `LinSCP:` marks of the edits of converted upstream code, the build options and the
environment variables of the tests (`LINSCP_GUI`, `LINSCP_CLI`, `LINSCP_TEST_VM`, ...), the
servers of the test VM (`linscp-sshd`, `/etc/linscp`, ...; `provision.sh` removes the former
ones and moves their keys and data). The header of the session log gives the name of the
application instead of upstream's "WinSCP". All tests pass, with the VM.

## M9 — fidelity to upstream (done, 2026-10-25)

Exit criteria met: the Commander, the Explorer, the site manager and the dialogs reviewed have
upstream's layout (their `.dfm` files and the screenshots of upstream's documentation:
`ui_commander`, `ui_explorer`, `ui_login`, `ui_copy`, `ui_properties`, `ui_synchronize`), checked
in screenshots of the headless KWin; the new controls have their L3 and E2E tests (`test_toolbars`,
`test_command_line`, `test_explorer`, `ToolbarsTest`, `PathLabelTest`, `HelpButtonTest`,
`IconThemeTest`, `test_queue_file_list`). All tests pass under ASan/UBSan, with the VM; the release build compiles
without warnings.

- Toolbars (`views/Toolbars.cpp`, `views/ScpCommanderToolbars.cpp`): upstream's toolbars of the
  Commander with their names, buttons and drop-down menus: Commands, Preferences (with the
  queue's button), Transfer Settings in one row, Sessions and Tabs, Sort, Custom Commands and
  the hot keys at the bottom hidden by default; the panels' two rows (`LocalTopDock`,
  `RemoteTopDock`): the path (with the bookmarks and the filter), the history (the visited
  directories in their drop-down menus), the navigation (with Find Files on the remote side,
  the tree), the files (Upload/Download with the background and the delete variants, Edit with
  the editors, Delete, Rename, Properties with the directory sizes, New) and the selection. The
  text is shown on upstream's important buttons only (`SelectiveToolbarText`), the icons have
  upstream's three sizes (`LargerToolbar`), the toolbars can be locked; their layout and
  their hidden buttons are kept in upstream's format (`ToolbarsLayout2`, `ToolbarsButtons`),
  shown and hidden in Options > Toolbars, Left Panel and Right Panel (as upstream's, swapped
  with the panels) and in upstream's popup menu of the toolbars (with Customize Toolbar). The
  Edit With menu lists the external editors (and Edit With..., Configure...), as upstream's.
- Path labels (`views/PathLabel.cpp`, upstream's `TPathLabel`): the full path above the files of
  each panel, in the colors of an active caption for the panel with the focus, its directories
  clicked to go to them, the filter mask clicked to change it (`*.*` under the mouse without a
  filter), shortened with "..." to fit; a double-click opens a directory. The path combo boxes
  are upstream's: the drives of the local panel (the documents, the desktop, the home, the root
  and the mounted media of `/media`, `/run/media` and `/mnt`) with the one of the directory
  selected, the directories of the remote path indented; a path can still be typed into them
  (they show the whole path for it). The Explorer keeps its address bar.
- The status bar of upstream: the notes, the protocol, the security (a lock, enabled when
  encrypted, with the cipher in its hint) and the time of the session; a double-click shows the
  server and protocol information. The "new tab" tab has upstream's caption. The size of the
  window and its maximized state are kept (`WindowParams`; the compositor places it).
- The Explorer's toolbars as upstream's: the address bar (the remote panel's path toolbar, in the
  window while the Explorer is shown), the standard buttons (the history, the navigation, Find
  Files, Download, Edit, Open, Delete, Properties, Rename, New, the console, the SSH client, the
  synchronizations), the selection, the sessions, the preferences (with the queue and the tree),
  the sort, the transfer settings and the custom commands; its View menu as upstream's. The
  Explorer has one status bar, with the remote panel's selection and the session's panels.
- The command line (upstream's `CommandLineToolbar`, Options > Command Line, Ctrl+Shift+M): the
  commands typed into it run in the shell of the session, in the console, kept in the history
  of upstream's `Commands`.
- The site manager's buttons as upstream's: Tools and Manage below the sites, Save with its
  drop-down menu (Save As, Set Defaults), Login with its own (Login, Open in SSH Client), Close
  and Help (the documentation of the dialog); the split buttons are push buttons with a
  drop-down arrow (`dialogs/SplitButton.cpp`), so Login stays the default button.
- The buttons of the dialogs as upstream's: a Help button wherever upstream has one, right of the
  other buttons, opening the page of upstream's documentation of the dialog (or of the page of
  the preferences and of the advanced site settings): the keywords are the `HelpKeyword`s of the
  forms, which `tools/dfm2cpp` keeps with their texts (`FormHelpKeyword`); the split buttons of
  upstream (Transfer settings with the presets, OK of the checklist, Minimize of keeping up to
  date) are split buttons, not two. The synchronization dialog has upstream's layout (the
  direction and the mode in rows, upstream's order of the options); the "do not show again" of
  the copy dialog is below its buttons.
- LinSCP's icons (`tools/icons/make_icons.py` generates `source/qt/icons/linscp`, an icon
  theme in the resources): colorful flat icons in the style of upstream's (yellow folders,
  white pages, green and blue arrows, red crosses), drawn from scratch, named as the freedesktop
  icons the GUI asks for, over the desktop's theme (which has the icons of the file types and
  the others LinSCP has not); the desktop's icons by a preference (Window > Use icons of the
  desktop theme, `DesktopIcons`). The application has an icon of its own (`linscp`, installed
  to the hicolor theme) instead of the theme's `folder-remote`: upstream's motif (a padlock with
  the blue and green transfers) drawn anew, the arrows in LinSCP's directions.
- The images of upstream's dialogs (its `DialogImages`, `LoadDialogImage`): LinSCP's own
  32-pixel pictures (`source/qt/icons/linscp/dialogs`, by the same generator, not a part of the
  theme) left of the controls of the copy (by the direction, and for moving), synchronization,
  keep up to date, console, duplicate, move to, open directory and location profiles dialogs, of
  several files in the properties, of the interfaces in the preferences; the message dialog has
  upstream's images of the types (and "Delete file" for the delete confirmations) instead of the
  style's icons. The console has upstream's layout (Close and Help right of the command).
- The file list of the queue (upstream's `QueueFileList`, Options > Queue > File List, also in
  the Queue drop-down of the toolbar, the Queue submenu of the toolbars' popup menu and the
  Options of the queue's popup menu): the files of the selected item (of a transfer in
  parallel connections), the processed ones grayed, below the queue with its own splitter
  (double-clicked to hide), its visibility and height kept (`QueueView\FileList`,
  `FileListHeight`). The height of the queue is kept when the splitter is moved.
- The tests allocate `TSessionData` on the heap: Delphi-style classes rely on the zero-filled
  memory of `TObject`'s allocation (a garbage `bool` on the stack, which UBSan reported).
- A smoke test of the release build (`test_smoke`, `integration.smoke_release`; also of the
  debug build, `integration.smoke`): the GUI offscreen, with its own profile, runtime directory
  and D-Bus, starts, connects to the local sshd (its host key pinned) and keeps running. The
  release build crashed at the start once (the queue's popup menu listed actions not created
  yet: null pointers in the debug build, which Qt skipped), which no test saw. For it the GUI
  takes upstream's `/log` and `/xmllog` for the session opened at the start.

Decisions:

- **No icons of WinSCP**: their license (`license.txt`, part B) forbids reusing them in other
  software. LinSCP draws its own, in a similar style (the last step of M9).
- The toolbars keep the order of upstream's positions, not the gaps (Qt packs them); the
  buttons of the toolbars have upstream's narrower drop-down arrows and separators (a proxy
  of the desktop's style). The window is 1200 pixels wide by default (upstream's 1090 for the
  wider fonts of the desktops), so that the panels' toolbars fit.
- Help buttons are right of the other buttons, as upstream's, not where the desktop's button
  boxes put them (left on KDE).
- Not ported: the Updates toolbar and the view styles of the panels (M8's decisions), the
  gaps between the toolbars of a row (Qt packs them), the images of the updates and of the
  tips (`Installer`, `Bulb On`).
- The local path combo box has the drives of Linux, not all the mount points: the root and the
  media mounted for the user; the home and the documents and desktop folders are upstream's
  special folders.

## M8 — completeness (done, 2026-10-25)

Preferences, the Explorer interface, tabs and workspaces, session import, translations,
packaging (PLAN.md, section 7).

- Tabs (`views/ScpCommanderSessions.cpp`, `app/TerminalManager.cpp` as upstream's
  `TTerminalManager : TTerminalList`): any number of sessions, each with its queue, in the tabs
  of `SessionsPageControl` (a `QTabBar` above the panels, with the "new tab" tab last). A
  session switched to shows its directories and the history and focused file of its panels
  (`PreservePanelState`, `TDirPanelState`; the local directory unless `PreserveLocalDirectory`).
  Tabs are closed (also by a middle click), duplicated, renamed, reordered by dragging,
  cycled by Ctrl+Tab; the Tabs menu with the opened tabs. A disconnected session (Disconnect
  Session, closed once done, or a lost connection of a session ever connected) keeps its tab
  with upstream's Reconnect button and reason; tabs of sessions of the same name tell their
  directories (`SessionTabNameFormat`). Closing the last session shows the site manager
  (`ShowLoginWhenNoSession`), an ad hoc session that fails is edited again. Sessions lost in
  the background are reported when activated (reconnected with `SessionReopenAutoInactive`,
  also in the background); the edited files of inactive sessions are uploaded through their
  queues, their sessions reconnected when asked. Sessions of the command line and of other
  instances open in new tabs.
- Workspaces: Save Workspace (`TSaveWorkspaceDialog`: passwords, a desktop shortcut, the
  automatic saving), the Workspaces and Sites menus (folders as submenus), Alt+1..0 activate
  the tabs. Closing the application with sessions is confirmed as upstream (`ConfirmClosingSession`,
  pressing No saves the workspace automatically from then on) and the workspace is saved on
  close (`AutoSaveWorkspace`, the site manager selects it next time); transfers of any session
  in the queue are confirmed (upstream asks for the current session's only). Sites remember
  their last directories when their sessions close (`UpdateDirectories`, as upstream).
- Desktop shortcuts (`app/DesktopShortcut.cpp`, upstream's `CreateDesktopSessionShortCut`): a
  desktop entry in the desktop directory that opens the site or workspace.
- Preferences (`dialogs/PreferencesDialog.cpp`, Options > Preferences, Ctrl+Alt+P, also from
  the site manager's Tools, the presets menu's Configure and Customize of the custom commands):
  the navigation tree with upstream's pages Environment (confirmations, notifications),
  Window, Panels (with Remote and Local), Editors (with the editor dialog,
  `dialogs/EditorPreferencesDialog.cpp`) and Internal editor (with its colors), Transfer
  (presets) with Drag & Drop, Background and Endurance, Network, Security (the master password
  set, changed and removed with `TMasterPasswordDialog`, trusted host certification
  authorities with `TSshHostCADialog`), Logging, Integration (a desktop icon, the default
  handler of the URL schemes by `xdg-mime`) with Applications, Commands (replaces M6's dialog
  of the custom commands), Storage (the temporary directory). Their options work: the delete
  confirmation of the trash (`ConfirmRecycling`, `DeleteToRecycleBin`), the beep once a long
  operation or the queue completes (`BeepOnFinish`, the freedesktop sound theme by
  `canberra-gtk-play`), the path in the title (`PathInCaption`), the incremental search of
  the panels (`PanelSearch`), the format of the sizes, the natural sorting, the directories
  by name, the panel font, renaming without the extension (`RenameWholeName`), the site's
  local directory as Home (`DefaultDirIsHome`), the double-click action, the inaccessible
  directories, the periodic refresh of the remote panel, the check of edited files not
  changed on the server, the free space warning of downloads to the temporary directory,
  the options of the temporary directories of edited files and their cleanup on startup
  (`TemporaryDirectoryCleanup`, by the only running instance), the silent disconnect of idle
  sessions and upstream's automatic reconnect after a countdown in the error of a lost
  connection (`SessionReopenAutoIdle`).
- Selection (`views/ScpCommanderMark.cpp`, `TDirView` and `TDirPanel` of `views/DirPanel.cpp`):
  the Mark menu (select and unselect by a mask with `dialogs/SelectMaskDialog.cpp`, all,
  invert, clear, restore the selection of the last operation, the files of the extension of
  the focused file, with upstream's keys of the numeric keypad), upstream's Norton-like
  selection (`NortonLikeMode`, by default the keyboard only moves a focus rectangle, Insert
  and Space select, Shift selects without unselecting, a file selected by a click is
  unselected by the keyboard), the selection kept over reloads, the filter of a panel
  (Ctrl+Alt+F, the counts of the hidden and the filtered files in its status bar, clicked to
  show them), Compare Directories (Shift+F2, `CompareByTime`, `CompareBySize`). The pages
  Commander (also swapped panels, the Explorer's keyboard shortcuts, location profiles) and
  File colors (`FileColors`, the files of the masks in their colors) of the preferences, with
  upstream's color menu (`dialogs/ColorMenu.cpp`: the palettes of the sessions and of the
  fonts, the custom colors picked before, More Colors), also for the colors of the editor.
- Advanced site settings (`dialogs/SiteAdvancedDialog.cpp`, the site manager's Advanced
  button with its menu): upstream's pages that apply to the protocol of the site (the
  environment, the directories, the recycle bin, the encryption of files, SFTP, the shell
  and SCP, FTP, S3, WebDAV, the connection, the proxy with its detection from the
  environment, the tunnel, TLS, SSH with the ciphers, the key exchange, the authentication
  with the private key, its certificate and its public key, the bugs, the note) and the color
  of the site, shown in the site manager and on its tabs (`ColorIcon` of `app/QtTools.cpp`).
  The keys of other formats are converted to PuTTY's (`app/KeyTools.cpp`); the public key is
  installed into the server's authorized keys (`TTerminalManager::UploadPublicKey`). The raw
  settings of the site (`TSiteRawDialog`) and the transfer settings rule of the site (its
  preset) are in the menu of the button; the Manage menu opens the site in the SSH client and
  creates its desktop icon. `dialogs/TreePagesDialog.cpp` is the base of the dialogs of pages
  in a navigation tree (the preferences too).
- The layout of the panels (`views/DirTree.cpp`, `TDirPanel`): the directory trees
  (upstream's drive views, Ctrl+Alt+T, Options > Local/Remote Panel; the local one of the
  file system, the remote one of the visited directories and of the directory cache, as
  upstream's), above or left of the files (`TreeOnLeft`), the status bars, the Local and
  Remote menus as upstream's (Go To, Sort with Ctrl+F3..F7, Columns with the columns shown
  or hidden, sized automatically or reset, also in the menu of the header), the columns of
  upstream's panels (the extension, the group, the link target and the type of the remote
  files hidden by default), all kept in upstream's format (`DirViewParams`, `DriveView`,
  `StatusBar` of `Interface\Commander\LocalPanel` and `RemotePanel`).
- The Explorer interface (`Interface`, the Interface page of the preferences, applied at once):
  the same window with the remote panel only, its tree on the left, the menus (Files,
  Commands, Mark, Tabs, View) and the standard buttons of upstream's Explorer, the address
  bar of the panel (the full path or the name only, `ShowFullAddress` of the Explorer page),
  upstream's Explorer keys (`ExplorerShortcuts`: Ctrl+T downloads, F5 refreshes, ...), the
  downloads and the synchronizations with the last local directory
  (`LastLocalTargetDirectory`), its own layout of the panel and tabs (`Interface\Explorer`).
- Import of sites (`dialogs/ImportSessionsDialog.cpp`, Tools > Import Sites of the site
  manager): the sessions of PuTTY (its files in `~/.putty/sessions` or the XDG directory, with
  the host keys of `sshhostkeys`, `TAppConfiguration::SelectPuttySessionsForImport`),
  FileZilla (`~/.config/filezilla/sitemanager.xml`), OpenSSH's `~/.ssh/config` (its keys
  converted to PuTTY's), an INI file and the hosts of `known_hosts` (also pasted).
- Commands of the session (the Tabs menu, the menu of the tabs): the server and protocol
  information (`dialogs/FileSystemInfoDialog.cpp`: the protocol, the host key and certificate
  fingerprints, the capabilities, the space available, copied to the clipboard), the color of
  the tab (kept in the state of the session, saved with it and its workspace), Change
  Password, Install Public Key into Server, Clear Caches.
- Commands of the files (`views/ScpCommanderFileCommands.cpp`): the popup menus of the panels
  (upstream's file popups and the popups of the directory out of the files, also by the menu
  key; a file clicked that is not selected becomes the selection), the links (New > Link,
  Edit Link, `dialogs/SymlinkDialog.cpp`: remote symbolic and hard links, local symbolic and
  hard links in place of upstream's Windows shortcuts), the locks (Files > Locking, WebDAV),
  Calculate Directory Sizes (Alt+Shift+Enter, the sizes shown in the panel until it is
  reloaded).
- Synchronized browsing (Commands > Synchronize Browsing, Ctrl+Alt+B): the other panel follows
  the changes of the directory of one, a missing directory is created when confirmed (else the
  browsing is not synchronized anymore), Home goes home in both panels; kept in the state of
  the session and its workspace.
- Generate Session URL/Code (Tabs menu) and Generate File URL (File Names of the remote files),
  `dialogs/GenerateUrlDialog.cpp`: the URL with its components, the script file, a shell
  script (in place of upstream's batch file) and the command-line arguments of
  `linscp-cli`; the core's RTF with its colors and links is shown as HTML
  (`app/RtfText.cpp`), the links open the documentation.
- The site manager's Tools: Export/Backup Configuration and Import/Restore Configuration (the
  application restarts with the restored configuration, as upstream), Clean Up
  (`dialogs/CleanupDialog.cpp`: the configuration file, which holds the sites and the caches
  too, the random seed file, the temporary directories; a configuration file cleaned up is not
  saved again). The test builds use Qt's file dialogs (`AA_DontUseNativeDialogs`), which the
  tests drive.
- Translations (`app/Translations.cpp` of the application layer, `qt/app/FormTranslator.cpp`):
  upstream's `translations/*.ini` as they are, installed to `share/linscp/translations` (the
  source tree's for the builds). The language of the configuration (`Language`, the
  Languages page of the preferences, applied on the next start) or of the system (gettext's
  `LANGUAGE`, `LC_ALL`, `LC_MESSAGES`, `LANG`; upstream's codes map to locales). The resource
  strings are replaced by their names (`rc2cpp` registers the names, `rtl::SetResourceString`);
  the GUI's texts are the English texts of upstream's forms, a `QTranslator` maps them to the
  translated ones by the keys of the forms (`tools/dfm2cpp` generates the English texts of the
  `.dfm` files); the strings of the Delphi units (the buttons of the messages, the columns of
  the panels) from the `[WinSCP_DRC.rc]` section; Qt's own translations; right-to-left
  languages. The CLI is translated too (its tests run in English, as do the GUI tests).
- Branding: the name of the application in upstream's texts is LinSCP (`rc2cpp --brand`, and
  the translations when loaded). The About dialog (`dialogs/AboutDialog.cpp`, the site
  manager's Tools and the Help menu, with Contents (F1, the documentation), Product Homepage
  and Support Forum, the project's GitHub pages): the version (upstream's, of the core), the
  copyright of WinSCP, the translators, the third-party components (Qt in place of upstream's
  VCL libraries) and the license (installed to `share/licenses/linscp`).
- Packaging (`packaging/arch/PKGBUILD`): the package of Arch Linux, built from the checkout
  (`makepkg -si`): the binaries, the desktop entry, the translations, the license; built with
  `LINSCP_RELEASE_BUILD` (upstream's `BUILD_OFFICIAL`: the version is not a development
  build's, not to be distributed).

Decisions:

- **No local browser tabs** (upstream's local-local Commander tabs): the local panel has no
  local file operations; without a session the remote panel offers a new session, as before.
- **Terminals are never abandoned** (left to their threads when they do not react to
  cancelling): upstream does it with the active one, which would have to be replaced in the
  window, and the queue of its session refers to it.
- Preferences not ported: the pages of the automatic updates and of the Windows shell (Send
  To, the search path), the registry storage and the custom INI file (the INI file is the
  only storage; its path is shown), the authentication agent choice (OpenSSH's only; its
  socket is chosen instead, see "Authentication agent socket"), PuTTY's
  registry key and host CAs, the drives of drag and drop, the tips, the smooth scrolling of
  the editor, the search of the preferences. The other encoding of the internal editor is
  ISO-8859-1.
- The GUI tests give each run a temporary directory of its own (`TMPDIR`), as the
  application cleans up the temporary directories of its previous runs.
- The shortcuts of the numeric keypad are taken by the panels from their key events: Qt matches
  shortcuts without the keypad modifier on xkb, as the keys of the main keyboard, which the
  incremental search needs. The directory trees of the Commander (`TreeOnLeft`) come with the
  Explorer interface.
- **The Explorer is a layout of the main window**, not another window (upstream's
  TScpExplorerForm next to TScpCommanderForm on their common base): the interface is switched
  at once, the hidden local panel keeps the local directory of the session; there are no icon
  and thumbnail views of the files (the report view only).
- **Translations by the English texts**: the GUI is not built from the forms, so its texts are
  matched to the forms' English texts (without the accelerators); a text that differs from
  upstream's stays English. A translated text gets no accelerator where the English one has
  none (titles, headers).
- **The help is upstream's documentation** (`ShowHelp` opens WinSCP's online documentation of
  the keyword): it describes the same application, LinSCP has no documentation of its own.
  Generate Code does not generate PowerShell scripts nor the code of the .NET assembly (which
  is not ported).
- Advanced site settings not ported: PuTTY's terminal settings of the site (upstream edits
  them in PuTTY through its registry; PuTTY on Linux keeps its sessions in files and the
  sessions open in it by their command line) and the generation of a key by PuTTYgen (a
  command line tool on Linux).

## M7 — desktop integration (done, 2026-10-25)

Exit criteria met: files are dragged and dropped and copied and pasted between LinSCP and
Dolphin in the headless KWin (`test_gui_desktop`, against the local sshd); the other
integrations have their E2E tests there too, with fake services of the desktop shell. All
tests pass under ASan/UBSan, with the VM; the release build compiles without warnings.

- Drag and drop (`views/ScpCommanderDragDrop.cpp`, `TDirView` of `views/DirPanel.cpp`): the
  panels drag their selected files and take drops on their free space or on their
  directories (highlighted): uploads and downloads between the panels, moves (copies with
  Ctrl) within the remote panel, uploads of the files of other applications. The operations
  run once the drop ends, with the copy dialog of drag and drop (upstream's
  `DDTransferConfirmation`: "do not show again" checked until turned off, which a
  notification tells and undoes).
- Remote files offered to other applications (`app/ExportedFiles.cpp`), in upstream's two
  modes (`DDFakeFile`, on by default on KDE Plasma):
  - the target tells the directory: drags speak Ark's drop protocol (the MIME types
    `application/x-kde-ark-dndextract-service` and `-path`; Dolphin and the other KIO
    applications call `org.kde.ark.DndExtract.extractSelectedFilesTo` with the directory of
    the drop), the clipboard has a fake empty directory as upstream, whose copy is found by
    KIO's notifications of added files (`org.kde.KDirNotify.FilesAdded`), removed, and the
    files are downloaded there;
  - otherwise the files are downloaded to a temporary directory once the target asks for
    their URLs (deleted after two minutes or with the application).
- The file clipboard (`views/ScpCommanderClipboard.cpp`): upstream's Copy to Clipboard
  (Ctrl+C) and Paste from Clipboard (Ctrl+V), file names (Shift+Ctrl+C, Ctrl+Alt+C) and
  panel paths (Ctrl+[, Ctrl+]) as text. Pasting downloads our remote files (local panel),
  duplicates them (remote panel), uploads files of other applications (moved when cut:
  `application/x-kde-cutselection`, `x-special/gnome-copied-files`), opens a session URL or
  a path.
- The command line (`views/ScpCommanderCommandLine.cpp`, upstream's `Execute` and
  `GetLoginData`): a site, a URL or a folder of sites, `/upload` (`/uploadifany`,
  `/defaults`) and the file of a URL downloaded, then the application closes (the once done
  operation of the progress window now reaches the core); `/privatekey` is the default key
  of sessions (upstream's `DefaultKeyFile`).
- A single instance (`app/SingleInstance.cpp`): a session without an operation goes to a
  running instance (`ExternalSessionInExistingInstance`, not with `/newinstance`) over
  `org.linscp.LinSCP` on the session bus, which the instances queue for; the XDG
  activation token of the launcher is passed along.
- `source/qt/desktop/linscp.desktop`: the URL schemes upstream registers (sftp, scp, ftp,
  ftps, ftpes, dav, davs, s3) and a New Window action. Install rules for the binaries and the
  desktop file.
- Notifications (`app/Notifications.cpp`, upstream's balloons, `BalloonNotifications`,
  `NotificationsTimeout`): the queue got empty or needs the user while hidden or in the
  background (a click shows the queue), the transfer confirmation turned off; a click passes
  the activation token of the server to the window. Without them the application asks for
  attention (`FlashTaskbar`).
- The system tray (`views/ScpCommanderDesktop.cpp`): minimizing the application by its own
  commands (keep up to date's Minimize to System Tray, the progress window's Minimize, with
  `MinimizeToTray`) hides its windows behind a StatusNotifierItem.
- The progress in the task manager (`app/TaskbarProgress.cpp`): the operation in the
  foreground, the synchronization or the single active queue item, as
  `com.canonical.Unity.LauncherEntry` updates.
- Sleep and shut down once done (`app/ComputerPower.cpp`): the queue's once empty choices and
  the progress window's Once Finished, through systemd-logind, interactively (polkit asks).
- Open in SSH Client (Ctrl+P, upstream's Open in PuTTY; `app/OpenInPutty.cpp`): the command
  of `PuttyPath`, by default PuTTY when installed, else ssh in the terminal emulator of the
  desktop; the parameters of the session are added in the syntax of the client (OpenSSH or
  PuTTY's command line), unless the command has the patterns of the site.
- Harness: other applications are inspected and driven over AT-SPI (`wlh-atspi.py`,
  `Session.accessibles`, `do_popup_action` for context menus, which Qt keeps out of the
  tree), `tools/testenv/dolphin.py` drives Dolphin, `desktop_services.py` fakes the
  notification server, the tray watcher, the task manager and logind; the probe pastes and
  copies text.

Decisions:

- **Two modes of offering remote files**, as upstream's two drag and drop modes. Qt 6.12
  reads the URLs of data it offers at once (for the document portal), and targets of Qt wait
  for data a second only and read the clipboard as soon as they are focused (Dolphin); so a
  download on demand works only for fast transfers and targets without that limit (GTK).
  The KDE mode needs no data: its drags carry only Ark's MIME types (Dolphin reads the URLs
  of a drag while hovering, which would start the download).
- **Sessions of other instances only when no session is open** (no tabs yet); the other
  instance opens its own window otherwise.
- **The harness has a system bus of its own**: nothing in a test reaches the real one (which
  could suspend or power off the computer); `start_system_bus` serves fake system services.
- **Exceptions do not cross Qt's code**: the handlers of actions pass their exceptions to
  `HandleApplicationException` (`ExecuteHandler`); Qt is not built for exceptions and
  skipped the guards on its stack.
- **Minimizing to the tray is by LinSCP's own commands**: Wayland does not tell a window it
  was minimized. Windows of modal loops are minimized instead of hidden (hiding ends the
  loop).
- Notifications go only to a running server (no D-Bus activation: Plasma's activatable one
  waits for a shell).
- The icon of the desktop file and of the tray is the theme's `folder-remote` until the
  branding (M8).
- `PuttyPath` keeps upstream's key; its default is detected (PuTTY is rarely installed).
- **No Dolphin service menu** (the user's decision): upstream's Send To has no counterpart in
  the file manager; `linscp /upload` stays.

Not ported yet (or not possible):

- The local panel does not take files of other applications (dropped or pasted): it has no
  local file operations (upstream leaves them to Explorer).
- Drops of data without files (an image of a browser), drops on the queue, the command line
  switches `/synchronize`, `/keepuptodate`, `/edit`, `/refresh`, `/explore`; upstream's beep
  once an operation completes (`BeepOnFinish`).
- Open in SSH Client does not export host keys to the client nor use PuTTY's `-pwfile`
  (`PuttyPassword` passes `-pw`).

Findings for M8:

- The preferences need the options of M7: `DDFakeFile`, `DDTransferConfirmation`,
  `BalloonNotifications`, `NotificationsTimeout`, `MinimizeToTray`, `FlashTaskbar`,
  `ExternalSessionInExistingInstance`, `PuttyPath`.
- With tabs, the sessions of other instances open in new tabs.
- In a fresh profile in the harness, Dolphin reports Ctrl+V as an ambiguous shortcut; the
  tests paste through its menu action.

## M6 — the features of the GUI (done, 2026-10-25)

Exit criteria met: each feature has its E2E test in the headless KWin (`test_gui_ssh`
against the local sshd, `test_gui_vm` against the test VM), most also L3 tests of their
dialogs (`tests/unit/qt`); the screenshots were reviewed. All 292 tests pass under
ASan/UBSan, with the VM; the release build compiles.

- Rename stays the in-place rename of M5; moving remote files has its dialog (below).
- The properties dialog (`TPropertiesDialog`, F9) with the permissions editor
  (`TRightsFrame`): size calculation, owner and group (by ID where the protocol needs it),
  permissions, recursion, checksums (with the separate shell session where the protocol has
  none), S3 tags and ACL. Local files get the same dialog (upstream shows the shell's), their
  permissions are changed as `chmod -R` would (`app/LocalFiles.cpp`).
- The copy dialog with the transfer settings (`TCopyParamsFrame`, the custom settings and
  preset dialogs, the presets menu, the file mask editor), move (F6), the duplication
  (Shift+F5: directly, via the separate shell session or a local temporary copy) and move
  (Shift+F6) of remote files, the transfer settings toolbar with presets selected by their
  rules. Histories of combo boxes are kept in the configuration (`History\<name>`).
- The transfer queue (`TQueueController`, `views/ScpCommanderQueue.cpp`): background
  transfers from the copy dialog, the queue panel with its toolbar (process queue, query,
  error, prompt, execute now, suspend, resume, cancel, move up/down, delete completed, once
  empty: stay idle or disconnect), pending user actions popped up automatically, the panel
  shown always, when not empty or never. The session upkeep runs on a timer
  (`TTerminalManager::Idle`: keepalives of the session, the queue, its events), which M5
  lacked.
- Find files (`TFileFindDialog`, Alt+F7, modeless): the search by a file mask in a
  remote directory, focusing, downloading and deleting the found files.
- Synchronization (`TFullSynchronizeDialog`, Ctrl+S; `views/ScpCommanderSynchronize.cpp`):
  directions, modes (files, mirror, timestamps), criteria, the comparison progress, the
  checklist (`TSynchronizeChecklistDialog`: check, reverse, calculate sizes, synchronize
  directly or in the queue) and the summary.
- Keeping the remote directory up to date (`TSynchronizeDialog`, Ctrl+U): the local
  directory is watched with inotify (`app/DiscMon.cpp`, through `TSynchronizeController`),
  its changes are uploaded, deletions reflected, new subdirectories watched; the log of
  the changes, the full synchronization first (asked by default), errors only logged when
  continuing on errors. The requests of threads to the main thread (`TThread::Synchronize`)
  are run from the Qt event loop (`WakeMainThread`).
- Bookmarks and location profiles: the open directory dialog (`TOpenDirectoryDialog`,
  Ctrl+O; Ctrl+B adds the current directory) with the bookmarks of the site and the shared
  ones, the location profiles (`TLocationProfilesDialog`: both directories at once, in
  folders, renamed in place, moved by drag and drop or to a folder), switching between the
  two, the bookmarks in the drop down menu of the panels' button, the shortcuts of the
  shared bookmarks (Ctrl+0..9, Shift+Ctrl+Alt+A..Z; `app/ShortCuts.cpp` converts the VCL's
  `TShortCut`). Stored as upstream (`Bookmarks`, `Interface\UseLocationProfiles`,
  `Interface\UseSharedBookmarks`).
- The console (`TConsoleDialog`, Ctrl+Shift+T): commands in the shell of the session (the
  separate shell session where the protocol has none), the panel follows a changed
  directory.
- Custom commands (`app/CustomCommands.cpp`, `views/ScpCommanderCustomCommands.cpp`): the
  list under the keys of upstream (`CustomCommands`, with upstream's defaults), the
  Commands > Custom Commands menu with "Enter..." (ad hoc) and the last command, their
  shortcuts, the command dialog (`TCustomCommandDialog`) and the parameters prompted for.
  Remote commands run in the shell of the session (results in the console or the
  clipboard); local commands on local files, or on remote files downloaded to a temporary
  directory and uploaded back once changed.
- Editing (`views/ScpCommanderEditor.cpp`): F4 edits the selected files with the editor of
  the list of editors (`app/EditorPreferences.cpp`, under upstream's `Interface\Editor`
  keys) that matches them, Open opens them in the application of the desktop, Shift+F4
  creates a new file, double-click edits (upstream's default). The internal editor
  (`TEditorForm`: find, replace, go to line, UTF-8 or ISO-8859-1, the BOM and the line
  endings of the file kept); the remote files are edited in temporary copies, which the
  editor manager (`app/EditorManager.cpp`) uploads (through the queue) once saved or
  changed by an external editor, and deletes once the editor is closed.

Decisions:

- Popup menus and shortcuts need the real input of the compositor: the automation hook
  reports the geometry of widgets and `LinScpGui.click_real` clicks them with `wlh-input`;
  items of open popup menus are activated by the hook. `wlharness` lists dialogs among the
  windows.
- Ctrl+Q stays the Quit of the Linux desktops; upstream's "go to queue" has no shortcut.
- Notifications of the queue (empty, pending user action) and shutting down or suspending
  the computer once it is empty are left for M7. With a single session (no tabs), a session
  closed once the queue got empty is freed, so it is not offered to reconnect.
- On Linux, the transfer mode is disabled for Unix servers (the same line endings), as
  upstream's attributes say; "Clear archive attribute" is hidden.
- Not ported yet: "Start in new window" of the synchronization dialogs (needs the command
  line switches of the GUI), minimizing to the system tray while keeping up to date (M7),
  moving, exploring and custom commands of the checklist.
- A dialog that grows (the log of keeping up to date) corrects a size the compositor sets
  from before (KWin re-sends the old size when it activates the window).
- Local custom commands (and other local programs) run by `/bin/sh -c`, as typed in a
  terminal; upstream's default "Print" command (`notepad.exe /p`) is `lp` (CUPS). The
  extensions (`.WinSCPextension`, PowerShell scripts) are not supported. Until the
  preferences (M8), Commands > Custom Commands > Customize opens their list in a dialog of
  its own (`TCustomCommandsDialog`, the "Commands" page of upstream's preferences).
- External editors are started detached (they survive LinSCP, as on Windows) and watched
  by their process ID. The other encoding of the internal editor is ISO-8859-1 (upstream's
  is the ANSI code page of Windows). Not ported yet: the editor color and window placement,
  "Edit With" with other editors (needs the editors page of the preferences, M8), the
  automatic configuration of a detected editor, the check that the remote file did not
  change meanwhile (upstream's preference, off by default).

Manual edits in upstream directories since M5:

- `core/Terminal.cpp`: `TCalculateSizeParams` zeroes itself with `memset`, which corrupted
  its `UnicodeString` member (a pointer in C++Builder, a `std::wstring` here); the member is
  constructed again (parallel downloads of the queue crashed).
- `core/SessionInfo.cpp`: the memory check of the application log (`/applog`) walked the
  address space from a null pointer with pointer arithmetic (undefined behavior, which
  UBSan stops); it adds to the address as an integer.

## M5 — GUI skeleton (done, 2026-10-25)

Exit criteria met: the E2E tests connect from the site manager, browse, upload, download
and operate on files, in the headless KWin, against the local sshd (SFTP with a key file
and with an SSH agent) and against the test VM (banner, password and keyboard-interactive
prompts); the screenshots were reviewed. All tests pass under ASan/UBSan (260 with the
VM); the release build runs.

- `source/qt` (Qt 6 Widgets): the `linscp_qt` library and `linscp`. The application
  object shows the exceptions that escape event handlers (as the VCL does); `ProcessGUI`
  processes the Qt events. Object names are the component names of upstream's `.dfm` files.
  - `app/`: `TTerminalManager` (one session yet: connecting in a `TTerminalThread`, the
    handlers of the terminal's events, reconnecting after a fatal error, the master
    password prompt), the Qt parts of `core/Interface.h`, helpers.
  - `dialogs/`: the message dialog (`TMessageForm`: answers with aliases and submit
    handlers, never ask again, timer, timeout, Ctrl+C), simple dialogs and the input
    dialog, the site manager (`TLoginDialog`: the tree of sites, folders and workspaces,
    the basic settings, save/edit/delete/rename in place/clone/new folder/defaults/paste
    URL), the save site dialog, the authentication window (`TAuthenticateForm`: log,
    prompts, banner), the progress window (`TProgressForm`), the copy and create
    directory dialogs (without the transfer settings and attributes yet).
  - `models/`, `views/`: the file panels (`TDirModel`, `TDirPanel`): local directories
    read with POSIX calls (names keep their bytes), a copy of the terminal's remote
    directory; directories first, the parent directory, history, path box, focus kept
    over reloads; the Commander window (`TScpCommanderForm`) with menus, toolbars, the
    current panel and the commands: copy (upload/download), rename in place, delete
    (local files to the trash), create directory, show hidden files.
- The automation hook (`LINSCP_AUTOMATION`, on in the `dev` preset; `app/Automation.h`):
  a Unix socket with a JSON API to describe and drive the widgets by object names.
  `tools/testenv/linscp_gui.py` runs the GUI in a harness session and drives it;
  `tests/integration/guitests.py` is the base of the L4 tests (`test_gui`, `test_gui_ssh`,
  `test_gui_vm`); `LINSCP_GUI_KEEP` keeps the sessions with their screenshots. L3 tests
  of components on the offscreen platform: `tests/unit/qt` (`linscp_qt_tests`).
- `TAppConfiguration` stores the settings of the GUI under the keys of `WinSCP.ini`
  (`Interface`: `ConfirmDeleting`, `ShowHiddenFiles`, `LastStoredSession`,
  `OpenedStoredSessionFolders`).

Decisions:

- **A single session** until the tabs (M8); a failed connection opens the site manager
  again, a lost one offers to reconnect, and the session is closed otherwise.
- **Qt keywords off** (`QT_NO_KEYWORDS`): `Q_SIGNALS`, `Q_SLOTS`, `Q_EMIT`.
- **Commands of the automation that act reply before they act**, so that a modal window
  they open serves the next requests. Key events of the hook are synthetic (no shortcuts);
  shortcuts and drag and drop need the real input of `wlh-input`.
- Delphi-style objects in new code are allocated on the heap (zero-filled), also the
  exceptions the GUI creates.
- LeakSanitizer ignores what Qt's Wayland plugin leaves at exit (`libwayland-client`).

Manual edits in upstream directories since M4:

- `core/Queue.cpp`: `TTerminalThread` read `FPendingIdle` uninitialized (the thread is not
  a Delphi object, its memory is not zero-filled).
- `core/SecureShell.cpp`: the error of PuTTY's `backend_init` is freed.

Findings for later milestones:

- The XDG portal sometimes does not know LinSCP's app ID when the application starts
  right after the harness session (a race in the portal; matters for D&D in M7).
- Core strings mention WinSCP (e.g. the host key prompt); a branding pass with M8.
- The advanced site settings, the transfer settings of the copy dialog, the attributes of
  new directories, the editor/open actions on double click and grouped buttons of the
  message dialog (upstream's drop-down menus) are M6/M8.
- Upstream remembers the last local directory of the panels and their columns; not yet.

## M4 — FTP/FTPS, WebDAV, S3 (done, 2026-10-24)

Exit criteria met: the L2 matrix of the protocols passes against the servers of the test VM
(200 tests, under ASan/UBSan and with the release build): SFTP and SCP; FTP with vsftpd
(LIST), ProFTPD and Pure-FTPd (MLSD), plain, explicit and implicit TLS, passive and active;
WebDAV with Apache and nginx over HTTP and HTTPS; S3 with moto over HTTP and HTTPS.

- **The FileZilla engine** (`source/filezilla`) builds with the subset of MFC that upstream
  already reduced to `CString`, `CFile` and `CTime` on the VCL (`libs/mfc`); no MFC shim of
  our own was needed. The engine's thread runs its Windows message loop on the platform
  layer.
- `source/linux`, `winapi/Messages.h`: message queues of threads (an eventfd each), message-only
  windows, `RegisterWindowMessage`, `Post`/`Get`/`PeekMessage`, timers (`WM_TIMER` generated
  when due, one at a time per timer). `WSAAsyncSelect` with the Windows semantics: an event is
  posted once until the call that re-enables it (`recv`, `send` that would block or sent
  partially, `accept`); `FD_CONNECT` when a connect completes; `FD_CLOSE` once the data before
  the end of the connection was read (`POLLRDHUP`; the socket is then not polled for reading,
  `recv` posts what follows). The sockets are polled by the thread of their window together
  with its queue and timers. `WSAAsyncGetHostByName` resolves before it returns; only the reply
  is posted.
- WinSock: the socket functions with Windows signatures are overloads of the POSIX ones for
  the `SOCKET` type (`recv(SOCKET, char *, int, int)`, ...); the error of a socket call is the
  thread's last error (`WSAGetLastError` is `GetLastError`, as on Windows). WinSock error codes
  are in `rtl/WinError.h`, mapped to errno values and back. Microsoft C runtime functions in
  `winapi/Crt.h`.
- `tools/testenv/vm/provision.sh`: vsftpd (port 21, implicit TLS on 990), ProFTPD (2121) and
  Pure-FTPd (2122) — Debian's FTP servers conflict with each other, so the last two are
  unpacked from their packages to `/opt/linscp`; Apache and nginx WebDAV; moto as the S3
  server with authentication enforced and nginx as its TLS proxy; a self-signed certificate
  kept across runs. moto verifies signatures against the URL with the query decoded, so it
  runs with the URL as the client sent it (`s3-server.py`).
- L2 tests: `tests/integration/vmtests.py` (the VM, a remote directory or S3 bucket per test,
  the remote files as seen on the VM, the matrix every protocol passes), `test_cli_vm`,
  `test_cli_vm_ftp`, `test_cli_vm_webdav`, `test_cli_vm_s3` (label `vm`, one at a time).

Decisions:

- **ASCII transfers use Linux line endings**: the core's local line ending is LF (it was
  CRLF, so ASCII downloads over SFTP and SCP wrote CRLF). The FileZilla engine leaves ASCII
  conversion to the server, as CRLF is the Windows line ending; on Linux it converts CRLF to
  LF in downloads and LF to CRLF in uploads, as FileZilla 3 does. A CR before a LF of a local
  file is content (SFTP, SCP), or a line end already (FTP, where it is not doubled).
- **`data()` of an empty RTL string is NULL**, as in C++Builder; the core passes optional
  values to libs3 that way (the S3 session token).
- libs3's zero-length variable length arrays are not reported by UBSan (`vla-bound`).

Manual edits in upstream directories since M3:

- `filezilla/FtpControlSocket.cpp`: local paths delimited by `/` (directories created for a
  download, the overwrite prompt), no replacement of `:` in local file names, `RAND_MAX`
  overflows (`RAND_MAX` is `0x7FFF` on Windows), `std::transform` with `::towlower`.
- `filezilla/AsyncSslSocketLayer.cpp`: after a partial send, the rest was buffered from the
  wrong offset and later data was sent before it; a BIO read could overflow its stack buffer;
  the TLS session reused for data connections leaked (upstream bugs; Windows non-blocking
  sockets rarely send partially).
- `filezilla/TransferSocket.cpp`, `.h`: ASCII line endings; `RAND_MAX` overflow.
- `filezilla/AsyncProxySocketLayer.cpp`: `in_addr` has no `S_un` on Linux.
- `libs/libs3/src/request.c`: neon's zero-length body reads (a rewind) are not passed to the
  core's callbacks (they copied zero bytes to a NULL buffer).
- `core/Configuration.cpp`: the local line ending.

Findings for later milestones:

- Proxies (the engine's proxy layer, neon's, PuTTY's) are not tested yet; the VM could run a
  SOCKS and an HTTP proxy.
- With the address family on auto, an FTP host name that does not resolve fails with
  "Connection failed." only (upstream does the same); IPv4 only reports it.
- `CTime` of `libs/mfc` uses `localtime`, which is not thread-safe (as upstream).
- The S3 server keeps objects in memory; restarting it (provisioning) creates a new key.

## M3 — SSH and the CLI (done, 2026-10-24)

Exit criteria met: `linscp-cli` works for SFTP and SCP; the L2 tests pass against the local
sshd (under ASan/UBSan and with the release build) and against the test VM (passwords,
keyboard-interactive, password change, resume, synchronize; host keys and the agent locally).

- **Ported application files**: `tools/bcb2clang/convert.py` writes converted copies of the
  files of upstream's `source/windows` listed in `PORTED_FILES` to `source/app` and
  `source/cli`; they are edited on `master`, so upstream changes arrive through the regular
  merges (`UPSTREAM.md`). Ported so far: `ConsoleRunner`, `GUIConfiguration`, `ProgParams`,
  `SynchronizeController`.
- `source/app` (`linscp::app`), the application layer shared by the front ends:
  `TGUIConfiguration` (resource modules of translations dropped: the internal locale only),
  `TAppConfiguration` (the INI file `$XDG_CONFIG_HOME/linscp/linscp.ini` unless `/ini=`,
  the master password of `TWinConfiguration`), `TProgramParams` (the process's arguments as
  they are), `TDiscMonitor` on inotify (a thread, changes reported with
  `TThread::Synchronize`), the common parts of `core/Interface.h`, helpers of upstream's GUI
  code (`ApplyTabs`, `FormatMainFormCaption`, ...), string tables of `TextsWin1.rc`.
- `source/cli` (`linscp-cli`, the counterpart of `winscp.com`): the ported `ConsoleRunner`
  with `TUnixConsole` in place of the Windows consoles. It works as `winscp.com`: interactive
  on a terminal (line input, echo off for passwords, choices by a single key, Esc cancels),
  redirected input read and echoed line by line, redirected output not rewritten (progress
  lines are committed by the next line), `/stdout` and `/stdin` streams with messages on
  stderr. SIGINT is blocked in all threads and waited for by a thread of its own (no system
  call gets `EINTR`); it wakes up the console and `CheckSynchronize`. SIGPIPE is ignored.
  Not ported: `/dumpcallstack`, `/comregistration`, console titles.
- RTL: `TComponent` (ownership), `TThread::Synchronize`/`Queue` with `CheckSynchronize`,
  `WrapText`/`TSysCharSet`; `sprintf`'s `%ld` is 32-bit.
- L2 tests (`tests/integration/test_cli_ssh.py`, label `ssh`): unittest (as the other Python
  tests; pytest is not installed) with `tools/testenv/linscp_cli.py`, which runs the CLI with
  an isolated HOME, XDG directories and TMPDIR, without the user's SSH agent, and on a
  pseudo terminal for the interactive tests. They cover transfers (files, directories, masks,
  permissions, timestamps, resume, streams, Unicode names and names invalid on Windows), file
  operations, listing, synchronization, keepuptodate with Ctrl+C, host keys (fingerprints,
  the interactive prompt and the cache), public key, agent (an agent of the test's own) and
  passphrase authentication, XML and session logs, scripts and parameters, exit codes, stored
  sessions in an INI file. `/copyid` is not tested locally: the local sshd runs as the user,
  it would install the key in the user's own `~/.ssh/authorized_keys`.

- **Test VM** (Debian 13, an LXC container; its address in `LINSCP_TEST_VM`): reached as
  root over SSH with a key of its own (`tools/testenv/vm/state/`, ignored by git), never with
  the user's `~/.ssh` or agent. `tools/testenv/vm/provision.sh` (idempotent, run with
  `tools/testenv/testvm.py provision`) sets up a second OpenSSH server on port 2222 (the one
  on port 22 stays for root, so no test can lock the provisioning out) with test users per
  authentication method (`tools/testenv/vm/testvm.env`): password only, keyboard-interactive
  (PAM), an expired password, public key and password, a chrooted SFTP user, a user for
  `/copyid`. `tests/integration/test_cli_vm.py` (label `vm`) is skipped without the VM.
  As upstream, scripting asks for no other credentials once a pre-entered password was used
  (a password change needs the password typed in), and the CLI does not show banners (only
  the GUI does).

Decisions:

- **`long` is 32-bit in the converted core** (a `bcb2clang` conversion): Windows is LLP64 and
  the core relies on it (SFTP packets read `sizeof(unsigned long)` bytes, times are
  sign-extended with `static_cast<signed long>`, the HMAC code XORs keys in `unsigned long`
  steps). The RTL's `sprintf` takes `%ld` as 32-bit, as the Windows C runtime does. Where the
  core meets other code (PuTTY's `schedule_timer`, the C library's `swscanf`), the `long`s
  are edited by hand.
- **Field-backed property reads return a reference to the field** (`bcb2clang`): C++Builder
  reads the field itself, so `Rights.Number = ...` or `IncludeFileMask.Masks = ...` modify
  the field; with a getter returning a copy the assignments were lost.
- **No `inline` on member definitions outside of classes in source files** (`bcb2clang`):
  C++Builder emits them as external functions and other files call them
  (`TTerminal::LogEvent`); Clang does not emit them with optimizations, the release build
  did not link.
- **Storage keys are delimited by backslashes** (`THierarchicalStorage`), not by the path
  delimiter, so the INI file has the sections of `WinSCP.ini` (`[Sessions\name]`) and
  `/rawconfig` takes the same keys as on Windows.
- **Local file names follow Linux**: only `/` is invalid (`LocalInvalidChars`), no encoding of
  trailing spaces and dots, no reserved names (`CON`, ...), no `\\?\` prefix for long paths
  (`ApiPath`). The path traversal protection stays (`/` is encoded, or refused when the
  replacement is off; `.` and `..` from SCP are refused).
- Known upstream leaks on PuTTY's fatal error paths (WinSCP's seat throws a C++ exception
  through PuTTY's C code) are suppressed for LeakSanitizer in the L2 tests
  (`tools/testenv/lsan-suppressions.txt`); the tests that cancel the host key prompt run
  without leak detection (a packet of the abandoned key exchange has no frame of its own).
  The leak of `TlsCipherList` and of interrupted PuTTY callbacks were fixed.
- As upstream: SCP has no streams (`/stdout`, `/stdin`) and no newer-only upload; Ctrl+C at
  the prompt ends the console with exit code 0; in keepuptodate it ends watching and the
  script goes on.

Manual edits in upstream directories since M2 (see also the list in M2):

- `core/HierarchicalStorage.cpp`: backslash-delimited keys (also `TOptionsIniFile`).
- `core/Common.cpp`: `LocalInvalidChars`, `ValidLocalFileName`, `ApiPath`, the path delimiter
  in `DoRecursiveDeleteFile`, `TlsCipherList` frees its SSL objects.
- `core/PuttyIntf.cpp` (`schedule_timer`), `core/ScpFileSystem.cpp` (`swscanf`),
  `core/SftpFileSystem.cpp` (a pointer-sized token): the 32-bit `long`.
- `putty/putty.h`: `SeatOutputType` has the underlying type `int` in C++ (WinSCP passes
  `(SeatOutputType)-1`).
- `core/SecureShell.cpp` (`FreeBackend`): frees the PuTTY callback interrupted by an exception
  and the callbacks and packets left of the destroyed backend (LeakSanitizer).

Findings for later milestones:

- The default random seed file is `$XDG_DATA_HOME/winscp.rnd`, the default log file names
  use `%TEMP%` (not set on Linux) — to settle with the preferences (M8).
- `TGUIConfiguration` has no translations (resource modules); M8 brings the `.ini`
  translations.
- The interactive console has no line editing beyond the terminal's own (no history).

## M2 — Core compilation (done, 2026-10-24)

Exit criteria met: `liblinscp-core` (`linscp::core`) links into executables, and the L1
tests of core logic (`linscp_core_tests`) pass under ASan/UBSan.

- `bcb2clang` converts statements too: `try`/`__finally` (a `::rtl::TFinally` scope guard,
  also in macro definitions), references to methods (`::rtl::MethodPtr(Object,
  &TClass::Method)`, resolved with a table of the classes of all core files and the RTL
  properties), non-public inheritance from Delphi-style classes (made public) and unscoped
  enumerations (given the underlying type `int`). `convert.py` converts a tree,
  `update-upstream.sh` records conversions on the `upstream-converted` branch (`UPSTREAM.md`).
- `tools/rc2cpp` generates C++ string tables from the `.rc` files (`TextsCore*.rc`,
  `TextsFileZilla.rc`); they register with the RTL's `LoadStr` before the core's static
  objects are constructed.
- `source/linux` (`linscp::linux`): the Windows API the core uses, with C linkage, in
  `include/winapi/` (SDK header names in `include/`): files (a `HANDLE` is an fd), kernel
  objects (events, threads, processes, waits that poll sockets), WinSock on POSIX sockets,
  time zones from tzdata, CryptoAPI on OpenSSL, an empty registry, COM stubs, XDG folders,
  version information.
- PuTTY: the portable sources of WinSCP's `Putty.cbproj` plus `source/putty/unix`, derived
  from PuTTY 0.85's `unix/` with WinSCP's changes (callback sets per session, `uxsel` per
  callback set, the agent via `SSH_AUTH_SOCK`, subprocesses waited for with pidfds, storage
  through the core's registry hooks, character sets via iconv). `SecureShell` waits on the
  session's file descriptors with `poll()`.
- neon and libs3 build from the in-tree (WinSCP-modified) sources with the system OpenSSL
  and expat (`source/libneon`, `source/libs3`).
- The FileZilla engine is MFC-based and stays for M4; `source/libfilezilla` implements
  `TFileZillaIntf` with a stub whose `Init` throws, so the core links and an FTP session
  fails to open with an error.
- `tests/unit/core`: the test implementation of `core/Interface.h` (no UI, configuration
  without storage) and tests of file masks, listing parsing, permissions, remote paths,
  session URLs, transfer settings and general helpers.

Decisions:

- **Third-party code was pulled into M2** (PuTTY's `unix/`, neon, libs3): the core is
  monolithic, even a file mask test links `TTerminal` and with it every file system.
- **Delphi object semantics in the RTL**: `TObject::operator new` and the storage of thrown
  objects (`--wrap=__cxa_allocate_exception`) are zero-filled, as Delphi objects are; the core
  leaves fields uninitialized (`TSessionData`, `ExtException`). Delphi-style objects in new
  code must be heap-allocated, as in C++Builder.
- **Dialect conversions instead of manual edits** where C++Builder semantics differ: public
  inheritance from Delphi classes (C++Builder allocates and casts them ignoring the access),
  `int` enumerations (C++Builder, like MSVC; `TGssLib(-1)` compares as negative). On Windows
  `wint_t` is `wchar_t`, so the RTL adds `wchar_t` overloads of `towupper`/`towlower`.
- The core's headers are system headers for its consumers (their upstream warnings are not
  reported in our code).
- The application name and the SSH client version string are the front end's
  (`AppNameString`, `SshVersionString` in `Interface.h`); LinSCP uses `LinSCP`.

Manual edits in upstream directories (keep the list current; `git diff upstream-converted
master -- source/core source/putty libs` shows them):

- `core/Common.cpp`, `HierarchicalStorage.cpp`, `Queue.cpp`, `CoreMain.cpp`,
  `SecureShell.cpp`, `Terminal.cpp`: pointer/integer casts that truncate on LP64 (module
  handles, file handles, `TStrings::Objects` flags), a functional cast of a closure type.
- `core/PuttyIntf.cpp`: does not include `windows/platform.h` (the PuTTY headers bring the
  platform's own).
- `core/SecureShell.cpp`: the event loop waits with `poll()` on the session's descriptors
  (`EventSelectLoop`).
- `putty/puttyexp.h`: `select_result` is declared by the platform header.
- `libs/neon/src/config.h`: includes `neon-linux-config.h` outside Windows.

Findings for later milestones:

- SIGPIPE must be ignored by the applications (writes to closed sockets).
- Local paths: audit `\\` literals in the core (e.g. `FileName + L"\\*"` in
  `DoRecursiveDeleteFile`), `\\?\` long path prefixes (`ApiPath`), `ValidLocalFileName`
  (Windows-invalid characters, path traversal protection) — M3, with the transfer tests.
- Unavailable on Linux: local-to-local synchronization through COM `IFileOperation`,
  SSPI/NTLM for WebDAV; moving to the trash only in the home directory's file system.
- `SessionInfo`'s memory statistics use `VirtualQuery` with pointer arithmetic from NULL,
  which UBSan may report.
- `Security.cpp` has a size assertion that fails only in `_DEBUG` builds (not defined).
- Exceptions copied with their implicit copy constructors share `ExtException`'s
  `FMoreMessages` (C++Builder never copies Delphi objects); watch for double deletes under
  ASan when exceptions are rethrown by value.
- Upstream bugs (also on Windows, left as they are): `UnixExtractFileExt` returns a wrong part
  of a path that has directories (its only caller passes a name); `ParseShortEngMonthName`
  passes `ShortMonthNames.Size()` as the highest index, so an unknown name reads one element
  past the array (inside `TFormatSettings`, unnoticed by ASan).

## M1 — RTL shim (done, 2026-10-24)

Exit criteria met: the shim's L1 tests pass under ASan/UBSan, and the core headers, converted
by `bcb2clang`, parse against the shim (`unit.bcb2clang.test_core_headers`; the only
exceptions are `PuttyIntf.h`, `NeonIntf.h` and `WebDAVFileSystem.h`, which stop at the
missing PuTTY/neon headers of M3/M4).

`source/rtl` (`linscp::rtl`): the Delphi RTL subset the core uses, in standard C++. Headers
named like C++Builder's (`System.hpp`, `SysUtils.hpp`, `Classes.hpp`, `vcl.h`, ...) in
`source/rtl/include` include the implementation headers in `source/rtl/include/rtl`.
Tests: `tests/unit/rtl` (GoogleTest).

- System: `UnicodeString`, `AnsiStringT` (`AnsiString`, `UTF8String`, `RawByteString`),
  character set conversions, `sprintf` with Windows conventions, `TObject`/`__classid`,
  `TMethodPtr` (the replacement of `__closure`), `Set`, `DynamicArray`, `StaticArray`,
  `TVarRec`/`ARRAYOFCONST`, `TDateTime`, `Variant`, resource strings, command line, `Random`,
  Windows types and error codes.
- SysUtils: exceptions, `Format` and float conversions with Delphi rounding, integer and
  string routines, file names, files, `FindFirst`, dates, `TFormatSettings` (from the locale),
  `TEncoding`. StrUtils, Math, DateUtils (with `TTimeZone`), TimeSpan, Types.
- Classes: `TPersistent`, `TList`, `TStrings`/`TStringList`, streams; Contnrs (`TObjectList`),
  SyncObjs (`TCriticalSection`, `TEvent`), IniFiles (`TMemIniFile`), Masks (`TMask`), IOUtils,
  Base64 (Soap.EncdDecd), WideStrUtils, System.JSON, a read-only XML DOM on expat
  (Xml.XMLIntf/XMLDoc), declarations of System.Win.Registry.

`tools/bcb2clang/bcb2clang.py` converts the declaration-level dialect (pulled forward from M2,
it is needed for the headers to parse): `__property` and `__closure` declarations and
backslashes in `#include` paths. Statements (`try`/`__finally`, method pointer assignments)
follow in M2. Tests: `tests/unit/bcb2clang`.

Decisions:

- **C++17** for the whole project (was C++20 in M0). The core targets C++Builder's
  Clang-based compilers; C++20's rewritten comparison candidates make mixed-type comparisons
  with implicit conversions ambiguous (e.g. `Variant == UnicodeString`), which compile fine
  in C++17. The shim headers must stay C++17.
- **Properties get generated accessors.** Clang checks the access of a `__declspec(property)`
  accessor where the property is used, while C++Builder code declares public properties with
  private getters. Every converted property therefore gets inline accessors in its own access
  section that forward to the real ones (`__property_get_X`, `__property_set_X`); getters are
  `const` and call through `rtl::Mutable(this)`, so they work whether the real getter is
  `const` or not, and they return the real getter's type, as C++Builder does. Use sites stay
  unchanged.
- The ANSI code page is UTF-8, so `AnsiString`, `UTF8String` and `RawByteString` hold UTF-8
  and convert to each other by copying bytes. Other code pages go through iconv.
- UTF-8 decoding is lossless: invalid bytes map to U+DC80..U+DCFF and back
  ("surrogateescape"), so non-UTF-8 file names survive.
- OS errors reported by the RTL are **Windows error codes** (the core compares them with
  `ERROR_FILE_NOT_FOUND`, `ERROR_NO_MORE_FILES`, ...). errno values are mapped; those without
  an equivalent are encoded reversibly as `0x20000000 | errno`. `GetLastError`/`SetLastError`
  live in the RTL (`rtl/WinError.h`), the rest of the Windows API emulation will be in
  `source/linux`.
- `sLineBreak` is LF; file names are case-sensitive; `RenameFile` does not replace an
  existing target (like `MoveFile`); `FindFirst` treats `*.*` as `*` and only `*`/`?` as
  wildcards, as on Windows; attributes follow links and add `faSymLink` (like a Windows
  directory link: `faDirectory | faSymLink`).
- Locale-independent case mapping (C.UTF-8). `AnsiCompareStr`/`AnsiCompareText` compare by
  Unicode case folding (lowercase sorts first among otherwise equal strings), not by locale
  collation.
- `TEncoding::ANSI`/`Default` are UTF-8 without BOM, `TEncoding::UTF8` writes a BOM.
- Global RTL objects (`EmptyStr`, `FormatSettings`, `TEncoding` instances, `CmdLine`) use
  `init_priority`, so they are constructed before the core's static objects.
- Sources are ASCII; non-ASCII characters in literals are `\u` escapes.

Findings for M2:

- Delphi-style classes (derived from `TObject`) dispatch virtual calls made from constructors
  and destructors to the most derived class; C++ does not. The RTL accounts for it (e.g.
  `TObjectList`, `TStringList` free owned objects in their own destructors); the core's
  `TObject`-derived classes need an audit for virtual calls in constructors/destructors.
- Some overload sets are ambiguous on Linux where they are not on Windows, because `long` is
  64-bit (e.g. integer arguments mixed with `__int64`). The RTL adds `long`/`long long`
  overloads (`IntToStr`, `TVarRec`, ...) and makes `Min`/`Max` templates.
- `Common.cpp` passes `ShortMonthNames.Size()` (12) to `IndexStr` as the index of the last
  element; with C++Builder's `StaticArray` this reads one element past the end. To fix when
  the core compiles.
- `MakeMethod` (`Common.h`) and `NeonIntf.cpp` reinterpret closures as `TMethod`; the
  `TMethodPtr` layout differs, so these need a manual change (`TMethodPtr` has a
  data + function constructor for it).
- The core relies on `Variant` rounding floats half to even when converting to integers
  (`FtpFileSystem.cpp` time difference); implemented.

## M0 — Infrastructure (done, 2026-10-24)

- CMake + Ninja, Clang-only, presets `dev` (Debug, ASan+UBSan) and `release`.
- `tests/unit/ToolchainTest.cpp` verifies the compiler features the port relies on:
  `__declspec(property)` incl. indexed properties, 32-bit `wchar_t`.
- `tools/testenv/local_sshd.py` + `integration.local_sshd` test: unprivileged sshd, shell
  command, SFTP round trip, host key verification.
- `tools/wlharness`: headless KWin sessions, `wlh-input` (fake-input injector), `wlh-probe`
  (event-logging peer window), KWin scripting for window geometry/placement, screenshots via
  spectacle. `integration.wlharness` verifies screenshots, exact pointer coordinates, keyboard
  input, and real drag & drop between two applications.
- Upstream remote and vendor-branch workflow documented in `UPSTREAM.md`.

Findings:

- A Plasma session puts `~/.config/kdedefaults` into `XDG_CONFIG_DIRS`; inheriting it leaks the
  user's theme into test sessions (and a missing Aurorae theme makes KWin fall back to
  client-side decorations, which breaks geometry). The harness pins XDG directories and Breeze.
- Qt 6.12 always offers `application/vnd.portal.filetransfer` for dragged files, and the
  receiver gets no URLs if the document portal is broken (no fallback to `text/uri-list`).
  The portal needs FUSE; under `no_new_privs` the setuid `fusermount3` fails, so the harness
  runs each session in a user+mount namespace with capabilities kept for the bus-activated
  portal. Relevant for M7: LinSCP's drop handling depends on a working document portal.
- Qt logs to the systemd journal when stderr is not a terminal; the harness sets
  `QT_FORCE_STDERR_LOGGING=1`.

