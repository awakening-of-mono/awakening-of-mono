# Privacy and crash reports

The game sends nothing by itself. It has no accounts, no tracking and no automatic reports.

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

## Turn it off

In Options, on the General tab, set **Crash Reports** to Off. The game then does not ask. It still writes the files to your
device, and you can delete them.

A copy you build yourself has no **Report** choice.

## Remove a report

You can edit your issue on GitHub at any time. GitHub keeps the older text in the edit history until you
[delete it there](https://docs.github.com/en/communities/moderating-comments-and-conversations/tracking-changes-in-a-comment).
To have the whole report deleted, ask in the issue. What GitHub does with your data is in the
[GitHub privacy statement](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement).

[Crash reports](docs_site/docs/play/crash-reports.md) has more detail, and where the files are.
