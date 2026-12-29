# Privacy, updates and crash reports

The game has no accounts, no tracking and no automatic reports. By itself it does one thing on the internet: at each start
it asks GitHub if there is a new version. You can turn that off.

## Looking for a new version

- **When.** Once each time the game starts, and when you choose **Check Now** in Options.
- **What it contacts.** GitHub, where the game's releases are. The game fetches two small public files that describe the
  newest release. With **Pre-release Versions** on, it also reads the public list of releases.
- **What GitHub sees.** Your IP address, as with any page you open, and the name `AwakeningOfMono-Updater`. The game adds
  nothing about you, your device, your game or the version you have. The project itself receives nothing.
- **Downloading.** The game downloads a new version, also from GitHub, only after you choose **Update Now**.
- **Turning it off.** In Options, on the General tab, set **Check for Updates** to Off. The game then contacts GitHub only
  when you choose **Check Now**.

A copy you build yourself never looks for a new version.

## Online co-op

Online co-op is off unless you turn it on in the settings file. Nothing is sent until you host or join a game. Then:

- The game asks a server on the internet for your device's public address. The server sees that address. It is run by
  Cloudflare unless you name another one, or `none`, in `online_server`.
- The invite and reply codes hold your device's network addresses, public and local. Send them only to the person you
  play with.
- The two games then talk to each other directly and encrypted, so each player's device knows the other's address. The
  nickname you chose, your character and what your character does are sent. The host's device also sends its
  game's progress to the others, who play in it.

## After a crash

When the game crashes or freezes, it writes a report to a text file on your device. At the next start it may ask if you
want to report the problem. Nothing leaves your device unless you choose **Report**.

1. Choose **View** to read the whole report first.
2. Choose **Report** and your browser opens a GitHub page with the report filled in. The text is part of the page's
   address, so **GitHub receives it when the page opens**.
3. You can change or delete any part of it on that page.
4. When you submit it, it becomes a **public** issue under your GitHub account. Anyone can read it.

## What a report holds

- The game's version, the kind of error, and the parts of the game's code that were running
- Your system: operating system (and the model of an Android device), processor, memory, graphics card and driver
- Your picture settings: renderer, resolution, frame rate limit and texture pack
- Where in the game you were, the difficulty or mode, and how long you had played
- The mods that were on, and any debug options you used
- The last lines of the game's log

The game takes out your user name, your computer's name and the folders in file locations. Your saves, photos and settings
file are not part of the report. Please still read it before you submit it.

## The larger file on Windows

Most crashes on Windows also leave a "minidump" file on your PC. It is never sent. Someone may ask you for it in an issue.
**It can contain your Windows user name and other text from memory**, and a file you attach to an issue is public. You can
always say no.

## Turn crash reports off

In Options, on the General tab, set **Crash Reports** to Off. The game then does not ask. It still writes the files to your
device, and you can delete them.

A copy you build yourself has no **Report** choice.

## Remove a report

You can edit your issue on GitHub at any time. GitHub keeps the older text in the edit history until you
[delete it there](https://docs.github.com/en/communities/moderating-comments-and-conversations/tracking-changes-in-a-comment).
To have the whole report deleted, ask in the issue. What GitHub does with your data is in the
[GitHub privacy statement](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement).

[Updating](docs_site/docs/play/updating.md) and [Crash reports](docs_site/docs/play/crash-reports.md) have more detail.
