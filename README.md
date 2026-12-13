# <a href="data/prettywriter-mascot.png" aria-label="Open the full-size image"><img align="right" src="data/prettywriter-mascot.png" width="150" height="150" alt="" /></a> Pretty Writer™

Created and directed by **Alfredo Llaquet-Alsina**. Implemented by **ChatGPT**.

Pretty Writer™ is a desktop editor for people who want to keep their work in readable text files. Write in [**Writing View**](#write-and-save-a-manuscript), where you can see your titles, emphasis, links, images, and tables as you edit them. Choose [**Format → Pretty Text**](#read-the-underlying-pretty-text) to see exactly what another person will read when they open your manuscript in a plain text editor. When you save a manuscript called Harbor, the editor writes your words and formatting to `Harbor.pretty.txt`. You can open that manuscript in any ordinary text editor.

<table><tr><td><a href="https://github.com/AlfredoLlaquet/bsd-first"><img src="data/bsd-first.svg" width="88" alt="BSD first"></a></td><td>This application was built and tested on BSD first to make it run well on as many operating systems as possible.</td></tr></table>

Write a novel in Generic mode, or keep a collection of numbered pieces in Crumb mode. You can search a folder of manuscripts for a half-remembered sentence, compare the wording of two drafts, or export a formatted copy for an editor. Pretty Writer™ continues Crumb Writer. You can import a Crumb Writer 4.1.3 manuscript directly, including its formatting, bookmarks, names, and dictionary. **Help → Pretty Writer™ Help** opens this guide offline.

## Contents

- [Install on FreeBSD](#install-the-freebsd-development-build) · [Other platforms](#installing-a-platform-release) · [First manuscript](#write-and-save-a-manuscript) · [Files to keep together](#what-travels-with-your-document) · [Import a Crumb Writer manuscript](#import-a-crumb-writer-manuscript) · [Import and export](#import-and-export)
- [Writing prose](#from-a-page-of-notes-to-a-whole-book) · [Writing crumbs](#writing-crumbs-in-crumb-mode) · [Word counts](#how-words-are-counted) · [Statistics and daily count](#statistics-and-daily-count)
- [Pretty Text and formatting](#read-the-underlying-pretty-text) · [Edit the source](#editing-pretty-text-directly) · [Titles](#titles-and-emphasis) · [Spacing and tabs](#paragraph-spacing-tabs-and-lists) · [Smart lists](#smart-lists) · [Dividers](#dividers)
- [Tables](#tables) · [Links to files and passages](#hyperlinks) · [Images](#images) · [Fixed-width blocks](#fixed-width-blocks)
- [Right-click menu](#right-click-menu) · [Command Palette](#command-palette) · [What’s new in 0.7.0](https://github.com/AlfredoLlaquet/prettywriterapp/blob/development/packaging/release/changes/0.7.0.md)
- [Windows and tabs](#working-with-several-documents) · [Writing area width](#fit-the-writing-area-to-your-window) · [Writing and navigation](#writing-and-navigation) · [Keyboard shortcuts](#keyboard-shortcuts) · [Movement selections](#live-movement-selections) · [Panel layouts](#arrange-panels-and-columns) · [Unicode symbols](#insert-a-unicode-symbol)
- [Find and replace](#find-and-replace) · [Characters, recurring terms, and spelling](#characters-recurring-and-spelling) · [Dictionaries](#links-word-selection-and-dictionaries) · [Bookmarks and backups](#bookmarks-and-saves)
- [Nerd Section](#nerd-section) · [On-disk format](#plain-text-file-format) · [Source builds](#build-and-run-from-source) · [Verify a download](#verify-a-download) · [License](#license-and-warranty)

## Install the FreeBSD development build

The development package of Pretty Writer™ 0.7.0 is for **FreeBSD 15.1, amd64** (64-bit Intel or AMD). Sign in to GitHub and open [the FreeBSD development builds](https://github.com/AlfredoLlaquet/prettywriterapp/actions/workflows/check.yml?query=branch%3Adevelopment). Choose a successful build that includes **FreeBSD 15.1**. Under **Artifacts**, download `freebsd15-installer`.

Extract `prettywriter-0.7.0-FreeBSD-15-amd64.pkg` and `SHA256SUMS` from the ZIP into the same folder. Open a terminal in that folder and run the following command as root to install Pretty Writer™.

~~~sh
pkg install ./prettywriter-0.7.0-FreeBSD-15-amd64.pkg
~~~

Open **Pretty Writer™** from your desktop’s applications menu or run `prettywriter`. From a terminal, `prettywriter Harbor.pretty.txt` opens that manuscript. **Help → About Pretty Writer™** shows the installed version.

To update from an earlier development build of 0.7.0, save your manuscripts and close Pretty Writer™. In the folder where you extracted the new package, run `pkg install -f ./prettywriter-0.7.0-FreeBSD-15-amd64.pkg` as root. The `-f` option replaces the installed copy even when both builds have the same version number. To uninstall, run `pkg delete prettywriter` as root. Your manuscripts and their companions stay in their folders. This development delivery contains one FreeBSD package. For OpenBSD, Linux, Windows, and macOS, see [source builds](#build-and-run-from-source).

### Installing a platform release

These instructions apply when a Pretty Writer™ release supplies a package for your platform. The current development download is the FreeBSD 15.1 package above. For an installation from the development sources on any supported system, see [Build and run from source](#build-and-run-from-source).

**OpenBSD.** Put the downloaded `.tgz` in a folder of its own, [verify the download](#verify-a-download), and open a terminal there. Replace `VERSION` below with the version in the filename. Run the first command as root to install or the second to update. OpenBSD fetches the signed dependencies from your normal mirror and trusts the downloaded package in that folder.

~~~sh
env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add "$PWD/prettywriter-VERSION.tgz"
env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add -u "$PWD/prettywriter-VERSION.tgz"
~~~

Launch **Pretty Writer™** from the applications menu or run `prettywriter` in a graphical session. To remove it, run `pkg_delete prettywriter` as root.

**Linux.** Install Flatpak using your distribution’s software manager. From the folder containing the x86_64 bundle, run the following as your desktop account, substituting the release version for `VERSION`. Flatpak obtains the shared KDE runtime from Flathub when needed.

~~~sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install --user ./PrettyWriter-VERSION-Linux-x86_64.flatpak
~~~

Open **Pretty Writer™** from the applications menu or run `flatpak run org.thecrumbs.PrettyWriter`. To update, close the editor and repeat the install command with the newer bundle. To remove it, run `flatpak uninstall --user org.thecrumbs.PrettyWriter`.

**Windows.** Open the verified x64 Setup program. It installs for the current Windows account, adds a Start menu entry, and offers a desktop shortcut and an **Open with** entry for text files. Windows keeps your existing default editor. To update, close the editor and run the newer Setup. To uninstall, choose **Pretty Writer™** under **Settings → Apps → Installed apps** (**Apps & features** on Windows 10). If SmartScreen reports an unknown publisher, verify the downloaded file before allowing setup. [Microsoft’s SmartScreen guide](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation)

**macOS.** Open the verified universal disk image in Finder and drag **Pretty Writer™** to **Applications**. With the keyboard, select the app in the image, press **Command+C**, open Applications with **Command+Shift+A**, and press **Command+V**. Eject the disk image and launch the installed copy. If Gatekeeper requests approval for the verified app, the notice appears under **System Settings → Privacy & Security** after the first attempted launch. To update, quit the app and replace it in Applications. To uninstall, move it to Trash. [Apple’s guide to opening downloaded apps](https://support.apple.com/en-us/102445)

## Write and save a manuscript

Choose **File → New File**. Type a paragraph. Press <kbd data-command="paragraph-break">Enter</kbd> for the next one. Select a whole line or place the caret in it and choose **Main Title** or **Title 1–5** from **Style**. To emphasize a few words in that title or in ordinary prose, select them and use **Bold** or **Italics**. Click a title in the outline to bring it to the top of the editor.

Press <kbd data-command="save">Ctrl+S</kbd> to name and save your manuscript. **Save As** adds `.pretty.txt` once and keeps periods you include in the name. For example, `Harbor.v2` becomes `Harbor.v2.pretty.txt`. **File → Open** initially shows manuscripts ending in `.pretty.txt`. Choose **All files** to open an existing text file with another extension.

**Generic mode** is the usual starting point for prose. **Crumb mode** begins when the first line contains a collection title followed by `//` outside a web address. The status bar identifies the mode. GitHub shows the factory shortcuts. In the application’s Help, command labels follow your assignments. <kbd data-command="keyboard-shortcuts">F1</kbd> opens the [shortcut editor](#keyboard-shortcuts), which shows what each command uses on your computer.

## From a page of notes to a whole book

**Generic mode** is where you write novels, short stories, memoirs, essays, and articles. The same tools suit a lecture series, a speech, a research journal, interview notes, meeting minutes, a project proposal, a software specification, a technical manual, or the checklist you need this afternoon.

Choose a title style on any line to put it in the **Titles** outline. Select *borrowed* and press <kbd data-command="italics">Ctrl+K</kbd> for italics, or select a name and press <kbd data-command="bold">Ctrl+B</kbd> for bold. Between **Font** and **Style**, the **B** and *I* checkboxes turn bold and italics on or off. With just the caret, either checkbox sets that style for what you type next.

## Find the word you mean

American English spell check flags possible mistakes as you write, suggests corrections, and remembers the words you add to the document’s own dictionary. When a word is spelled perfectly and still feels wrong, <kbd data-command="offline-thesaurus">F7</kbd> opens an offline thesaurus. Alternatives are grouped by meaning, and <kbd data-command="thesaurusReplace">Enter</kbd> puts your choice straight into the sentence.

To look up a word or selected phrase in Merriam-Webster, press <kbd data-command="dictionary">Ctrl+Shift+L, D</kbd> for the dictionary, <kbd data-command="dictionary-synonyms">Ctrl+Shift+L, S</kbd> for the entry’s synonyms, or <kbd data-command="thesaurus">Ctrl+Shift+L, T</kbd> for the thesaurus. Your browser opens the chosen reference.

## Keep track of the world inside your writing

Suppose chapter one introduces *Mara Vale*, chapter eight calls her *the night clerk*, and halfway through chapter sixteen you want to reread her last appearance. Give Mara one entry in **Characters** with both names. From either name, <kbd data-command="previous-mention">F6</kbd> takes you to the previous mention under either identity. You can also see every occurrence with the surrounding passage. <kbd data-command="go-back">Alt+Left</kbd> brings you back to the sentence you were writing.

**Recurring** does the same for places, objects, organizations, and ideas. In a software specification, *emergency stop* and *E-stop* can belong to one entry. In a novel, *the spare key* and *the brass key* can belong to another. Both lists can quietly underline familiar terms and suggest their completion as you type.

**Titles** shows which section you’re in and lets you jump to another. **Visit History** brings back the paragraph you were editing a few minutes ago. For a place you want to find again next month, give it a **bookmark** with a category and a name, such as **Revision → Who gave Mara the key?** The bookmark follows the passage when you add or remove paragraphs above it.

## What travels with your document

When you use a manuscript’s lists, bookmarks, or personal dictionary, Pretty Writer™ stores their contents in the same folder. All four companion files are optional.

| Filename | What it keeps |
| --- | --- |
| `Harbor.v2.pretty.txt` | Your manuscript, including titles, emphasis, tables, image references, and links |
| `Harbor.v2.pretty.characters.txt` | People and the names they go by, one group per line |
| `Harbor.v2.pretty.recurring.txt` | Recurring subjects and their alternate names, one group per line |
| `Harbor.v2.pretty.bookmarks.json` | Categories, names, and clues that locate bookmarked passages |
| `Harbor.v2.pretty.dictionary.txt` | Words to accept in this manuscript, one per line |

Send the manuscript to someone who wants to read it. Include the companions when moving your writing tools to another computer. For a manuscript that references local pictures or other files, take those files along in the same relative folders. **Save As** copies existing companion contents to the new manuscript name.

All fonts, margins, blank-line settings, and shortcut assignments belong to your account and live in Pretty Writer™’s `settings.ini`. A manuscript carries only its writing and associated content.

## Write your own crumbs

A crumb is a short literary piece. It might be a story, a poem, a joke, or an observation that says everything it needs to in a single sentence. Alfredo Llaquet-Alsina created the form and encourages everyone to write crumbs of their own. Your collection can have its own voice, its own recurring genres, and even its own word for a crumb.

In **Crumb mode**, press <kbd data-command="new-crumb">Ctrl+N</kbd> to start your next piece. Each crumb has a numbered header, a title, and a body. It occupies one line in the plain text file and wraps comfortably on screen. The side panel shows its title and word count, and the **Genres** list keeps track of any series you develop. If your last haiku was *Haiku #17*, choose *Haiku* and Pretty Writer™ starts *Haiku #18*, even if it happens to be crumb 250 in your collection.

Alfredo’s collection is one example of what that plain text file can become. It powers the Crumb Reader at TheCrumbs.org, where readers can browse, search, and share a link to any individual piece. [Read the first crumb](https://www.thecrumbs.org/Reader/?crumb=1)

To open the site in your browser, click **Read Alfredo Llaquet-Alsina’s Crumbs at TheCrumbs.org** at the bottom of the window, or move to the link with **Tab** and press **Enter**. The link makes room for a movement command or a long message. If the window is too narrow to show the link, choose **Help → Open TheCrumbs.org**.

## Import and export

**File → Import** opens an editable, untitled copy. The supported inputs are Crumb Writer 4.1.3 manuscripts, DOCX, ODT, Markdown, HTML, RTF, PDF with a text layer, and ordinary or fixed-column text in a choice of encodings. Headings, paragraphs, emphasis, lists, and editable table cells are recovered where the source supplies them. A scanned PDF needs OCR first. Check the reading order of a PDF that uses several columns.

When opening a text file with an extension other than the native .pretty.txt, Pretty Writer™ offers import if more than half of the eligible prose lines show a common wrap width, the bytes suggest another encoding, or a file signature identifies a different format. The prompt says what it found. Choose **Import…** to examine the preview, **Open as text** to keep the original line breaks, or **Cancel** to return to the current document. When bytes admit more than one interpretation, choose the encoding that makes the words in the preview read correctly. Opening non-UTF-8 text this way preserves its physical lines. Subsequent native saves write UTF-8. Import creates a new manuscript and leaves the input file intact.

In the text import dialog, **Fixed cols.** joins consecutive wrapped lines into one paragraph. Blank paragraphs, marked headings, dividers, Pretty Text table rows, separate list items, and Crumb records keep their boundaries. Leave the box clear to preserve deliberate breaks in verse. An underline made of three or more matching strokes beneath a title can supply its style. For example, an underline of equals signs produces a Main Title, while hyphens produce Title 1. Review the converted text before saving it under a new name.

**File → Export** writes a separate copy. DOCX, ODT, HTML, and PDF keep your writing font and size, title font and levels, bold, italics, and dividers. You get the same formatting when you export from Pretty Text. To see the same fonts in an editable copy, install those fonts on the computer where you open the copy. If a font prevents PDF export, choose another font in Settings. For legacy text, choose a code page. If it cannot represent a character, the export stops before replacing the destination. **Fixed-width text** defaults to 80 columns. Enter another width in **Columns** when required. In fixed-width prose, one space after a period expands to two. Tables retain their own column widths and punctuation. Ordinary **Save** keeps the native UTF-8 manuscript and its companion files.

| Table export | What you get |
| --- | --- |
| Word (DOCX), OpenDocument (ODT), HTML | A table with editable cells, the selected borders, and proportional column widths. Editing the exported cells and importing the document brings back the edited contents. |
| PDF | A printable grid fitted to the page, with selectable cell text. |
| Markdown | The exact Pretty Text grid inside a fenced code block. Markdown readers display the columns in a fixed-width font. |
| Plain text, fixed-width text | The literal Unicode grid, including its padding and borders. Use UTF-8 for all four border styles. |

Imported formatting follows the information the source supplies. Explicit headings can keep their levels, and bold and italic text can retain both styles. HTML, Word, OpenDocument, and PDF can carry named links and pictures. In a plain-text export a named link reads as its label followed by the address in parentheses. For an illustrated manuscript, keep the source files reachable while exporting. Opening an external Office document with embedded pictures can create accompanying local image files so the imported manuscript can refer to them.

### Import a Crumb Writer manuscript

1. Keep the original manuscript and its companion files together. Choose **File → Import**, select **Crumb Writer** (`*.txt`) under **File type**, and open the manuscript itself. This choice tells Pretty Writer™ to read the file using Crumb Writer 4.1.3’s formatting rules. Choose **Plain text** for an ordinary text file that uses guillemets as quotation marks.
2. For a large manuscript, the import window shows progress and gives you **Pause**, **Resume**, and **Cancel**. Cancel returns you to the manuscript you were editing. When the import finishes, a new tab opens in Writing View with the converted manuscript, Characters, Recurring entries, bookmarks, and spelling words. A notice lists the imported or missing companions and reports conversion problems. If there are several warnings, choose **Show Details** in the import summary to read them.
3. Choose **Save**. Pretty Writer™ suggests a name beside the original. If that name would overlap an existing manuscript or any of its companions, it suggests a free name for the entire set. You can also choose a different name or folder. The original files remain available in Crumb Writer.

For a manuscript named `Harbor.draft.txt`, the first save uses the following names. Each companion is optional.

| Crumb Writer file | Pretty Writer™ copy |
| --- | --- |
| `Harbor.draft.txt` | `Harbor.draft.pretty.txt` |
| `Harbor.draft.txt.characters` | `Harbor.draft.pretty.characters.txt` |
| `Harbor.draft.txt.recurring` | `Harbor.draft.pretty.recurring.txt` |
| `Harbor.draft.txt.bookmarks` | `Harbor.draft.pretty.bookmarks.json` |
| `Harbor.draft.txt.dictionary` | `Harbor.draft.pretty.dictionary.txt` |

All six title styles, bold, italics, and combined emphasis carry over. For example, `— Arrival` becomes the Title 1 line `─ Arrival ─`. The dialogue `—Wait!` keeps its em dash. If only part of an old `{{inline-footnote}}` was emphasized, Pretty Writer™ keeps all its wording and warns about the emphasis it could not reproduce. Crumb headers and numbers, list numbering, prose spaces, and blank lines stay as written. Each old divider becomes a fine divider. A table keeps its borders, column widths, and cell paragraphs, including a 120-character table. Text inside cells wraps using Pretty Writer™’s spacing rules. If a grid’s cell boundaries are ambiguous, the importer preserves the text and identifies the affected lines.

Bookmarks retain their names and categories and follow their passages when table wrapping moves the text. Names retain their aliases and autocomplete exclusions. Manuscript-specific settings from earlier versions are skipped. Once saved, the converted manuscript uses Pretty Writer™’s ordinary **Open** command.

## Writing Crumbs in Crumb Mode

Each crumb has three parts on one line of the file. The first colon ends the **header**, and the second ends the **title**. Everything after the second colon is the **body**, which can contain more colons. The header consists of the collection’s **label**, a space, and the crumb’s **number**. Start at 1 so that crumb 200 occupies line 200. You can leave the title, the body, or both empty.

Start the first line with the title of your collection, immediately followed by `//` and the first crumb. Give the collection a distinctive label of its own. Here the collection is *Cranolos - Manolo’s Crumbs*, its label is `Cranolo`, and its first piece is *The Inspector*.

~~~text
Cranolos - Manolo’s Crumbs//Cranolo 1: The Inspector: A goose audits the moon for bumps.
Cranolo 2: Night Audit #1: The tide submits its receipts.
Cranolo 3: Night Audit #2: One receipt smells of salt.
~~~

The third piece is both **Cranolo 3** and **Night Audit #2**. Its header number gives its place in the collection. Its genre number counts only the pieces in the *Night Audit* series. Type `Night Audit #` in a later title to continue from the nearest earlier occurrence. To start the next piece in the series at the end of the file, press <kbd data-command="search-genres">Ctrl+Shift+4</kbd>, type part of the genre name, and press <kbd data-command="append-genre">Enter</kbd>. The editor fills in the header and title and puts the cursor at the start of the body. <kbd data-command="new-crumb">Ctrl+N</kbd> starts a crumb with an empty title. If a header number differs from its line number or a genre number falls out of sequence, the digits appear in bold red. <kbd data-command="next-numbering-warning">F4</kbd> takes you to the next numbering warning.

On screen, the header is italic, the title is bold, and the body uses your chosen writing font. <kbd data-command="nextTitle">Alt+Down</kbd> and <kbd data-command="previousTitle">Alt+Up</kbd> move forward and back between titles and bodies. <kbd data-command="next-paragraph">Ctrl+Down</kbd> moves to the next nonblank crumb. The **Words** row in the navigation panel counts the current crumb’s header, title, and body. It leaves out the collection title. The digits turn bold red at 121 words for an ordinary crumb and at 35 for an Onslaught. You can keep writing at any length.

Press <kbd data-command="copy-crumb">Ctrl+Q</kbd> to copy the current crumb. The copy leaves out the line break and, for the first crumb, the collection title. In Generic mode the same shortcut copies the current paragraph. In Crumb mode, <kbd data-command="copy-lowercase-header">Ctrl+1</kbd> copies just the lowercase header. For example, the header `Bóci 1` becomes `bóci 1`. Both commands leave your caret and selection in place. A message beside the caret tells you what you copied and disappears after about two seconds. If there is no crumb or header to copy, your clipboard stays as it was.

When you use **Copy crumb** in Writing View, the clipboard holds two versions of an illustrated crumb. Paste into Writing View and the picture reference travels with the words. Paste into a plain text editor and a single `●` marks the picture’s place. To copy the full reference as text, switch to Pretty Text first.

Each new piece appears immediately in **Visit history**. Its entry updates as you type the title. Two pieces with the same title still have separate entries.

To start your own collection in a blank document, type its title followed immediately by `//`. Press <kbd data-command="new-crumb">Ctrl+N</kbd> to create the first header on that same line. Replace the default label, `Crumb`, with your own. The editor reuses it for the next piece.

See how line 1 of Alfredo Llaquet-Alsina’s `Crumbs.txt` becomes *The Game* in the official Crumb Reader. The site reads the same plain text file, checks the numbers against the lines, and displays each piece with its title and body. A reader can open a link to that piece, mark it as a favorite, or search the rest of the collection. [Source text, line 1](https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Crumbs.txt#L1) · [Reader code](https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Reader/core.js) · [Read *The Game*](https://www.thecrumbs.org/Reader/?crumb=1)

## Writing Novels and Other Prose in Generic Mode

Press <kbd data-command="paragraph-break">Enter</kbd> when you finish a paragraph. Put the next paragraph on the next line. A long paragraph wraps as you write and reflows when you resize the window. A blank line can mark a pause in an essay or a scene break in a novel. The same plain text file can take a book from its first draft through editing to publication.

## Read the underlying Pretty Text

**Format → Pretty Text** displays the current manuscript, including unsaved changes, in the Pretty Text font. The same lines appear in the saved file. In Writing View the first two lines below are styled titles, *quiet* is italic, **red** is bold, and **the harbor** is a link.

~~~text
━ Harbor ━
─ The crossing ─
She opened the ◂red▸ case in the ◃quiet▹ cabin.
Read about ◖the harbor◗ (harbor.html).
~~~

In Writing View, moving the caret from the start of **red** to the end of the word takes three presses of the right arrow. The triangles that make the word bold take up no space. To see or select the triangles themselves, switch to Pretty Text. In a fixed-width block, every triangle, backslash, and space in the body appears exactly as you typed it.

Writing View accepts every character you type or paste. Use `« »` for quotations, use an em dash in a sentence, and even write `◂word▸` literally. In ordinary prose, Pretty Writer™ adds one backslash before each reserved sign that you enter as text. For example, what you write as `A━B` saves as `A\━B`. Your own backslashes remain. Copying Writing View into plain text gives the visible words and symbols. Copying from Pretty Text gives the source, including its escapes.

### Editing Pretty Text directly

Press <kbd data-command="switchManuscriptView">Ctrl+Shift+F9</kbd> to switch between Writing View and Pretty Text. In **Format**, a check mark identifies the current view. Your shortcut appears beside the other view. Choosing either view name switches views, even if you choose the checked one.

Pretty Text opens read-only. You can select, copy, and search the source. Choose **Format → Edit Pretty Text** to change the source. While you edit the source, Enter inserts one line break at the caret. Titles, lists, and blank lines follow the same rule. Tabs and spaces on either side stay as you wrote them. Pretty Writer™ suspends list continuation and smart punctuation. Choose **Format → Done Editing** to return to read-only Pretty Text.

Switch back to Writing View to continue writing where you left off. Even an unfinished link stays in the manuscript. If the caret was inside a hidden mark, Writing View places it at the nearest visible position. Switch straight back to Pretty Text to return to the exact source position. Switching views adds nothing to Undo.

Under **Settings → Writing**, **Pretty Text font** and **Pretty Text size** set the source typeface independently of the writing font. The defaults are 12 pt DejaVu Sans Mono on BSD and Linux, Cascadia Mono on Windows, and Menlo on macOS. The system fixed-width font is the fallback. The [Pretty Text v2 reference](docs/Pretty-Text-Format.txt), also under **Help → Pretty Text Format Specification**, gives copyable examples and the names and code points of the marks. In the reference window, each example appears in a fixed-width block. Select **Show Pretty Text source** to see or copy the complete specification with its outer boundary lines.

### Titles and emphasis

In Generic mode, use the toolbar’s **Style** list, the **Format → Style** menu, or a keyboard shortcut. Use <kbd data-command="main-title">Ctrl+Shift+K, M</kbd> for Main Title or <kbd data-command="regular-text">Ctrl+Shift+K, 0</kbd> for Regular Text. The five numbered titles have individual bindings in the Style list. The expanded Style list shows the current shortcut for each option. The closed control shows the style of the current paragraph. Main Title has the largest type. It can occur more than once and shares the top outline level with Title 1.

By default, all six title styles use your writing font. To choose another typeface for them, open **Settings → Generic mode** and check **Use a different font for titles**. The first time you check the box, **Title font** shows your writing font. Choose a family and press **Apply** to see the change in every open Generic-mode manuscript. **OK** applies your choice and closes Settings. **Cancel** discards changes since the last Apply.

Changing **Font size (points)** on the Writing tab resizes all six title levels together. Titles stay bold and keep the emphasis you added to individual words. Clearing the checkbox and pressing **Apply** restores the writing font. Checking the box again recalls your last choice. If that font is missing, Pretty Writer™ uses the writing font until your chosen font is available again. Crumb titles, fixed-width blocks, and Pretty Text keep their own fonts.

In Pretty Text, the six title styles look like this.

~~~text
━ Main Title ━
─ Title 1 ─
─ ─ Title 2
─ ─ ─ Title 3
─ ─ ─ ─ Title 4
─ ─ ─ ─ ─ Title 5
~~~

The main title uses the heavy horizontal line. Each numbered level uses that many light horizontal lines separated by ordinary spaces. Title 1 also has a closing light line. <kbd data-command="delete-previous">Backspace</kbd> edits the visible wording of a title, even down to an empty title, while keeping its level. Choose **Regular Text** to remove its title style.

| Format | What you see in Pretty Text | What you do in Writing View |
| --- | --- | --- |
| Italics | `◃quiet▹` (small hollow triangles) | Select the word and use <kbd data-command="italics">Ctrl+K</kbd> or the *I* checkbox |
| Bold | `◂red▸` (small solid triangles) | Select the word and use <kbd data-command="bold">Ctrl+B</kbd> or the **B** checkbox |
| Both | `◂◃quiet▹▸` | Apply both styles |

With just a caret, either control sets the style for the next text you type. In a title, explicit bold uses a heavier weight, or an underline if the font has no distinguishable heavier weight. Explicit italics stay italic. Pretty Writer™ keeps the emphasis marks next to the words and leaves surrounding spaces outside them. A literal backslash at the very end of an emphasized passage sits just outside its closing mark in the source.

### Copy and paste formatted writing

Copying from Writing View places the visible text and a formatted copy on the clipboard. Paste into another Pretty Writer™ manuscript to keep bold, italics, titles, dividers, or a whole table, including its dimensions and border style. Pasting into a plain text application gives the visible writing. An external application that supplies formatted clipboard data can contribute bold, italics, and explicit heading levels. Pasting plain text with triangle or circle characters keeps those characters visible. To paste the actual source for a title or table, choose **Edit Pretty Text** in the source view.

### Paragraph spacing, tabs, and lists

A blank line between consecutive titles can serve both titles. Smart lists continue across blank lines. The following application-wide settings control the line breaks you write and the spacing you see.

| Settings tab | Control | Default and effect |
| --- | --- | --- |
| Generic mode | Insert a blank line before or after a title | Both enabled. The blank on each side starts at 60% of regular text height. |
| Generic mode | Blank line height | 60% of regular text height for other empty lines |
| Generic mode | Auto blank line after paragraph | On. <kbd data-command="paragraph-break">Enter</kbd> leaves one empty line after a paragraph containing text. |
| Generic mode | Auto blank line after list item | On. <kbd data-command="paragraph-break">Enter</kbd> after a list item containing text uses this setting independently, including inside a table cell. |
| Generic mode | Extra margin after paragraph (% of regular line height) | 0%. A visual gap after each paragraph, including titles, dividers, blank lines, and cell paragraphs. |
| Crumb mode | Margin after paragraph (% of regular line height) | 25%. The gap appears after each crumb. |
| Writing | Tab width (columns) | 4. Each tab advances to the next stop. |

In Generic mode’s Writing View, Enter after a paragraph or list item containing text applies the corresponding setting. A written title uses **Insert a blank line after a title**. In either manuscript mode, Enter on an existing blank line adds one line break. For example, if there is one blank line between *Apples* and *Pears*, pressing Enter on that line leaves two. A line containing only spaces or tabs also counts as blank, even if you applied bold or italics. Inside a table cell, the new line stays in that cell.

Moving onto an existing blank line shows its configured height. Typing expands it to regular height. Deleting its last character restores the blank height. A freshly opened paragraph and the active writing line in an empty table cell start at regular height.

### Title spacing

Applying a title style reuses the nearest blank immediately above and below, independently on each enabled side. Only a missing blank on an enabled side is inserted. A line containing only spaces or tabs qualifies and keeps its characters. Additional blank lines stay in place. When two titles share a blank line, the lower title’s enabled **before** height takes precedence, followed by the upper title’s enabled **after** height. Changing a title’s level or returning it to Regular Text keeps surrounding lines.

The red **Leave this line blank for title spacing** hint identifies a title-side line. The hint appears only in the editor. Text you type there belongs to the manuscript.

### Spaces, tabs, and the end of the manuscript

Outside table cells, leading, repeated, and trailing spaces, real tabs, and trailing blank lines survive saving, autosaving, switching views, and reopening. In both views, a dim row of tildes with `~End~of~Manuscript~` in the center follows the last line, including any blank lines at the end. The marker stays out of selections, searches, word counts, saved manuscripts, and exports. Moving the caret onto or below the marker adds no lines. Typing there creates enough lines to reach your position.

<kbd data-command="insert-tab">Tab</kbd> outside a table inserts a real tab. At the default width, a tab after `abc` advances one column. In proportional text the distance between stops is measured in space widths. **Shift+Tab** has no default manuscript command outside tables. Inside a table, <kbd data-command="table-next-cell">Tab</kbd> moves to the next cell and <kbd data-command="table-previous-cell">Shift+Tab</kbd> moves back.

| Edit command | Shortcut | What changes in the active manuscript |
| --- | --- | --- |
| Remove Extra and Trailing Spaces | <kbd data-command="removeExtraSpaces">Ctrl+Shift+M, then S</kbd> | Reduces runs of ordinary spaces to one, including indentation, and strips trailing ordinary spaces. A spaces-only line becomes empty. Line breaks survive. |
| Expand Tabs to Spaces | <kbd data-command="expandTabs">Ctrl+Shift+M, then T</kbd> | Replaces real tabs with the spaces needed to reach their next stop in manuscript columns, independently of screen wrapping. |

Both commands clean the whole active manuscript, including text in table cells, even when you have selected only a few words. Cleanup preserves fixed-width blocks, hidden link addresses, nonbreaking spaces, and the padding that aligns table columns.

After cleanup, a dialog reports how many places contained repeated spaces and how many trailing spaces it removed, or how many tabs it replaced and how many spaces it inserted. Press Enter, press Escape, or choose **OK** to return to the manuscript. One Undo restores the original text. When there is nothing to change, the dialog says so and your previous edit remains available to undo.

### Smart lists

**Settings → Generic mode → Smart lists** enables continuation and recalculation. **Number titles in smart lists** extends it to headings. <kbd data-command="paragraph-break">Enter</kbd> after an item proposes the next label. Typing accepts it, and typing or pasting a marked item uses its marker once. Press Enter on an unused proposal to start one new unnumbered line. Backspace dismisses the proposal in place. **Edit → Continue list** (<kbd data-command="continue-list">Ctrl+Shift+Enter</kbd>) can request one continuation manually.

Bullets repeat their original marker. Numbered lists keep their punctuation, capitalization, and minimum digit width. For example, `(09)` continues as `(10)`, `Z.` as `AA.`, and `iii.` as `iv.`. A list continues across any number of empty lines, including the blank inserted by Enter. A line of ordinary prose ends a body list. A new heading, rule, or incompatible marker also ends it. Opening a document preserves its written numbering. Clear **Smart lists** to suspend both forms of automatic numbering, or clear only **Number titles in smart lists** to continue body lists on their own.

| Edit | Resulting labels |
| --- | --- |
| Insert between 2 and 3 in 1, 2, 3, 4 | 1, 2, 3, 4, 5 |
| Delete item 3 from 1, 2, 3, 4, 5 | 1, 2, 3, 4 |
| After 1, 2, 3, supply 1 and add another | 1, 2, 3, 1, 2 |
| Insert above the first item in 1, 2, 3 | 1, 1, 2, 3 |

A numbered Title 2 reading `2. Clocks` can give its first Title 3 the number `2.1.`. The following Title 2 gets `3.`. After a Title 3 numbered `3.1.`, apply Title 3 to a blank line to see `3.2.` suggested, or apply it to an existing paragraph to put `3.2.` before its words. Escape dismisses the suggested number on a blank title. An explicit new starting number begins a separate sequence. Undo restores an edit and its renumbering together. Saved numbers, bullets, and smart punctuation are ordinary UTF-8 characters.

Deleting the first item of a sequence passes its starting value to the next surviving item. Splitting an item inside its text creates a sibling. To start over in the middle, type the new number in place of the proposed one. A parent’s number travels with its children. If `2. Clocks` becomes `3. Clocks`, its child `2.1. Springs` becomes `3.1. Springs`. An unnumbered heading begins its own section.

**Edit → Renumber Current List** closes gaps in the numbered list at the caret, even when automatic numbering is off. On a numbered title it also updates child numbers when the parent changes. The starting number and numbering style are preserved. On reopening, a forward gap in an ordinary sequence can be closed by the command. A repeated or lower number begins another sequence. **Edit → Recalculate whole document** applies the recalculation across the manuscript.

### Dividers

Choose **Insert → Divider → Insert Divider…**, press <kbd data-command="insert-divider">Ctrl+Shift+H</kbd>, or use the **Divider** toolbar button. Select **Fine line**, **Thick line**, or **Double line** from the samples. The chooser remembers the last style you inserted. A divider draws across the writing area. Its manuscript line contains exactly 100 copies of `─`, `━`, or `═`, respectively.

Double-click a divider, or place the caret on it and choose **Insert → Divider → Change Divider Style…** (<kbd data-command="change-divider-style">Ctrl+Shift+K, D</kbd>), to change it in place. **Insert → Divider → Delete Divider** removes the selected divider. Typing on a divider starts text below it. Dividers stay out of Visit History.

### Tables

In Generic mode, choose **Table → Insert Table…**. The Table menu works in Writing View and while you edit Pretty Text. If Pretty Text is read-only, choose **Format → Edit Pretty Text** first.

In the Insert Table dialog, enter the number of rows and columns, the border style, and the total width in Pretty Text. The default is 100 character positions, from the left outside border through the right one. An empty table appears immediately. The available text width is divided as evenly as possible. A column needs at least one text position and one space of padding on either side. Neighboring cells share one border. A two-column table therefore needs at least nine positions.

| Border style | Appearance |
| --- | --- |
| Fine | Light outside and inside strokes |
| Thick | Heavy outside and inside strokes |
| Mixed | Heavy frame and light internal lines |
| Double | Double outside and inside strokes |

Writing View wraps each cell in the normal writing font. Widening the window can turn eight screen lines into two. The saved grid wraps each cell independently to its assigned Pretty Text width. Each row grows to fit its tallest cell. A wrapped word begins immediately after the cell’s left padding. The row highlight covers the full row, and Visit History keeps one entry per visited row.

~~~text
┌─────────┬──────────┐
│ Passage │ Revision │
├─────────┼──────────┤
│ Harbor  │ Draft    │
└─────────┴──────────┘
~~~

<kbd data-command="table-next-cell">Tab</kbd> and <kbd data-command="table-previous-cell">Shift+Tab</kbd> move to the next or previous cell, including empty cells. Arrows first move within the text. At a cell edge, <kbd data-command="character-left">Left</kbd> and <kbd data-command="character-right">Right</kbd> continue in reading order. <kbd data-command="line-up">Up</kbd> and <kbd data-command="line-down">Down</kbd> can continue in the same column. <kbd data-command="next-paragraph">Ctrl+Down</kbd> visits nonblank paragraphs within the current cell, then the cells to its right, then the next row from the left. <kbd data-command="previous-paragraph">Ctrl+Up</kbd> retraces that route. They skip empty cells, continue into the surrounding manuscript, and extend a selection when used with Shift.

<kbd data-command="paragraph-break">Enter</kbd> starts a new paragraph in the same cell and follows the applicable automatic blank-line setting. When no extra blank is requested, the new paragraph still reopens as its own paragraph. The manuscript marks its start with a nonbreaking space in the existing left-padding position. Initial spaces indent a paragraph. After the indentation, a run of ordinary spaces becomes one. A pasted tab advances to its tab stop within indentation and becomes one space between words. A tab keypress navigates. Bold, italics, and smart lists work inside cells. A list can continue down its own column. Titles apply outside tables.

The **Table** menu follows **Insert**. To change a row or column, place the caret in one of its cells. Table editing is available in writable Generic-mode manuscripts. The menu shows your current shortcuts. For a two-step shortcut, release the first combination before pressing the second key.

| Table command | Shortcut | Effect |
| --- | --- | --- |
| Insert Table… | <kbd data-command="tableInsert">Ctrl+Shift+Y, I</kbd> | Creates a table at the caret outside an existing table |
| Add Row / Delete Row | <kbd data-command="tableAddRow">Ctrl+Shift+Y, R</kbd> / <kbd data-command="tableDeleteRow">Ctrl+Shift+Y, D</kbd> | Inserts below the current row or deletes that row and its contents |
| Add Column / Delete Column | <kbd data-command="tableAddColumn">Ctrl+Shift+Y, C</kbd> / <kbd data-command="tableDeleteColumn">Ctrl+Shift+Y, X</kbd> | Inserts to the right or deletes that column and its contents |
| Change Table Style… | <kbd data-command="tableStyle">Ctrl+Shift+Y, S</kbd> | Changes borders and keeps the existing text and geometry |
| Change Table Width… | <kbd data-command="tableWidth">Ctrl+Shift+Y, W</kbd> | Sets the overall manuscript width |
| Change Column Width… | <kbd data-command="tableColumnWidth">Ctrl+Shift+Y, L</kbd> | Sets the current column’s text width. In a multicolumn table, the other columns share the remaining width. |
| Convert Table to Normal Text | <kbd data-command="tableConvert">Ctrl+Shift+Y, T</kbd> | Removes the grid and writes the contents of each row as a paragraph, in reading order |
| Delete Table | <kbd data-command="tableDelete">Ctrl+Shift+Y, Delete</kbd> | Removes the whole grid and all its contents |

Use the width commands to resize a table. If another column cannot fit, increase the overall width first. When you open a manuscript in Writing View, Pretty Writer™ can repair a hand-edited grid if the cell boundaries are clear. Switching views leaves your source characters intact. An ambiguous group of lines stays ordinary text.

### Hyperlinks

Choose **Insert → Hyperlink…** to create a link. If you selected words in the manuscript, they appear in **Linked words**. Otherwise, type the words you want readers to see. Enter a web address, a local filename, or a destination inside a manuscript in **Address**. Choose **OK**. The linked words appear underlined and keep their emphasis.

To change an existing link, place the caret in the link or select any part of its text. Choose **Insert → Edit Hyperlink…** to change the full text, the address, or both. If you typed a web address directly, changing the address alone updates the visible address. Give the link different words to display those words instead. **Remove Link** keeps the words of a named link.

<kbd data-command="editHyperlink">Ctrl+J</kbd> (also Command+J on a Mac) edits the link at the caret or a link whose entire label you selected. With any other selection, the shortcut creates a new link from the selected words. Words outside your selection keep their original destinations. In ordinary text with no selection, the shortcut opens a new link at the caret.

The status bar shows the link destination. If the address is too long to fit, hover over the shortened address or move keyboard focus to it to read the whole address. A normal click in the manuscript places the caret. **Ctrl+click** or <kbd data-command="follow-link-reference-or-mention">Ctrl+Shift+J</kbd> follows the link.

A local path is relative to the folder of the manuscript containing it. `pepe.html` opens the file beside that manuscript. `otherdocs/ADoc.pretty.txt` opens another manuscript in the subfolder. Save an untitled manuscript before using a relative external path. An address beginning with `#` refers to the current manuscript.

| Destination | Example |
| --- | --- |
| A named web link | `◖The Crumbs◗ (https://www.thecrumbs.org)` |
| Main title in another file | `otherdocs/ADoc.pretty.txt#main"The voyage"` |
| Second occurrence of a Title 2 in this file | `#tit2"Notes"[2]` |
| Regular paragraph starting with these words | `otherdocs/ADoc.pretty.txt#p"The clock in the station"` |

**Edit → Copy Title Address** (<kbd data-command="copyTitleAddress">Ctrl+Alt+J</kbd>) copies the filename, title level, and full visible title. **Edit → Copy Paragraph Address** (<kbd data-command="copyParagraphAddress">Ctrl+Alt+P</kbd>) uses the first ten words, or all the words in a shorter paragraph. On macOS, Command+Option+J and Command+Option+P also work. Matching ignores case and formatting. A title uses the complete wording at its level (`main`, `tit1` through `tit5`). A paragraph uses whole opening words, skipping a generated list number. The first match wins unless the address includes an occurrence number in brackets. Pretty Writer™ adds that number when needed. Pasting a copied address into another manuscript’s Hyperlink dialog computes the relative path from its new location. Following it reuses the open tab and brings the passage to the top of the editor.

### Images

Choose **Insert → Image…** with the caret where the picture belongs. Select a local file or enter its web address. **Original size** fits an oversized picture within the available width. Alternatively enter width and height in pixels, or a percentage of the available text width. **Keep proportions** links the pixel dimensions. In a table cell a percentage uses that cell’s available width.

Choose **Left**, **Center**, or **Right**, then **On its own line** or **Wrap text around image**. The preview shows how the text flows. With a centered picture, read the left part and then the right part of each wrapped line. When there is too little room beside the picture, the words continue below it.

**Settings → Writing → Space around wrapped images (% of regular font height)** sets the gap on all four sides in Writing View. The default is 25%. For example, if your writing font is 20 pixels high, the gap is 5 pixels. Choose any whole percentage from 0 to 200. You can see the change in open manuscripts and in the image preview. Choose **Apply** to keep the change or **Cancel** to restore the previous gap. Pictures set to **On its own line** use the usual paragraph spacing. The gap affects both writing modes and leaves exports unchanged.

In Writing View, inserting or clicking a picture selects it. An outline surrounds the picture, and the status bar shows its name, for example **Image · Harbor at dawn.jpg**. If the picture is missing, you can still select its placeholder. In a table, the status bar shows the row and column again when you return to the text. Double-click the picture or choose **Insert → Edit Image…** to change its settings. The same command appears on the picture’s right-click menu. When you close the image dialog, you can use the arrow keys in the manuscript again without first clicking the page.

- <kbd data-command="character-left">Left</kbd> and <kbd data-command="character-right">Right</kbd> move the caret just before or after the picture. <kbd data-command="line-up">Up</kbd> and <kbd data-command="line-down">Down</kbd> move to the previous or next writing line. If the next line in that direction contains only a picture, Pretty Writer™ selects the picture. Arrow keys never create lines.
- In Generic mode, select a picture that occupies its entire paragraph and press <kbd data-command="paragraph-break">Enter</kbd> to start a paragraph below it. You can also type or paste directly. Pretty Writer™ starts the paragraph and puts your text there. In a table, the paragraph stays in the same cell.
- If a picture shares a paragraph with words, typing while the picture is selected puts the text immediately after it. In a crumb, the picture and the words stay together. Use <kbd data-command="new-crumb">Ctrl+N</kbd> to start another crumb.
- With a picture selected, <kbd data-command="delete-next">Delete</kbd> or <kbd data-command="delete-previous">Backspace</kbd> removes its reference from the manuscript. The picture file stays on disk. **Undo** restores the picture. If you typed directly below a selected picture, one Undo removes the new text and the paragraph created for it.

Here are two image references as they appear in Pretty Text.

~~~text
● images/Harbor at dawn.jpg ○
● (50%,>,~) images/Harbor at dawn.jpg ○
~~~

The first image uses its original size or fits to the available width, sits on the left, and occupies its own line. The second uses half the available width, aligns right, and wraps the text beside it. The file stores the address, so keep local pictures with the manuscript when you move it. PDF, DOCX, and ODT exports include available image data.

### Fixed-width blocks

Choose **Insert → Fixed-Width Block → Create Fixed-Width Block…** to put the selected lines in a block. If you have no selection, the command uses the line at the caret. The language chooser starts on **Text**. Choose a language such as **JavaScript** for syntax highlighting. The status bar shows **Fixed-width block · Text** or the language you chose. A thin vertical line marks the left edge of the block in Writing View. It continues past blank lines and long lines that wrap to fit the window. Pretty Text shows the full source lines and lets you scroll sideways. <kbd data-command="paragraph-break">Enter</kbd> inserts a single line break, and tabs, indentation, repeated spaces, and blank lines stay as written. Smart punctuation and list continuation are suspended inside the block.

Creating a block keeps the source characters of the selected lines. A formatted title reveals its bars, and a hyperlink reveals its address. Inside the block, typing, pasting, and copying preserve each backslash and formatting mark. A complete block inside another block is part of the outer block’s text. Writing View shows both inner boundary lines and any language label. A single opening or closing line pasted into a block also stays visible, including its leading space and any language label. Find and Replace can change the block’s text, including complete lines. **Copy Block Contents** copies the body exactly as written. The block’s own boundaries are visible in Pretty Text.

Use the menu or the following shortcuts. For a two-step shortcut, release the first combination before pressing the second key.

| Command | Shortcut | Result |
| --- | --- | --- |
| Create Fixed-Width Block… | <kbd data-command="mono.create">Ctrl+Shift+K, B</kbd> | Marks the selected lines and lets you choose the language |
| Change Block Language… | <kbd data-command="mono.language">Ctrl+Shift+K, L</kbd> | Changes highlighting, or selects plain Text |
| Copy Block Contents | <kbd data-command="mono.copy">Ctrl+Shift+K, C</kbd> | Copies the visible lines, including indentation |
| Convert Block to Regular Text | <kbd data-command="mono.convert">Ctrl+Shift+K, R</kbd> | Keeps all the lines and removes the block formatting |
| Delete Block | <kbd data-command="mono.delete">Ctrl+Shift+K, X</kbd> | Removes the block and its contents in one undoable edit |

Open **Help → Pretty Text Format Specification** for complete, copyable examples, including text, C++, and JavaScript blocks.

## How Words Are Counted

Start at the crumb’s header and count through the end of its body. Each group of characters between spaces counts as one word. Tabs and other whitespace also separate words, as does an em dash. A slash with an ordinary space on each side separates words and contributes nothing to the count. Hyphens and apostrophes stay with their words, so `moon-lit / sand—bank` counts as three. Punctuation standing on its own counts as a word, too. That’s why `Crumb 2: :` has three words.

When you’re on line 1, the word count in the side panel leaves out the collection title. The **word count for the whole document includes it**. In the Cranolos example, the first crumb has 11 words. Its full line has 15 because `Cranolos - Manolo’s Crumbs` adds four, including the hyphen with a space on each side. To get the average, the editor divides the document’s total word count by the number of recognized crumbs.

Generic mode uses the same rules for spaces, em dashes, and slashes surrounded by spaces. A web address keeps its slashes. In a recognized table the editor counts the writing inside the cells. Borders, padding, and wrapping add no words. **Manuscript Statistics** counts headings as nonblank paragraphs. It leaves blank lines and heading markers out of the paragraph count, word count, and average.

## Working with several documents

<kbd data-command="open">Ctrl+O</kbd> opens a document in a tab. If it’s already open, you return to its tab, even in another window. Switch tabs with <kbd data-command="next-tab">Ctrl+Tab</kbd> and <kbd data-command="previous-tab">Ctrl+Shift+Tab</kbd>. The panels follow the active document. Each tab keeps its own undo history, search, bookmarks, dictionary, selection, and scroll position. **File → New File** and **Window → New Tab** open a blank tab in the current window. <kbd data-command="new-tab">Ctrl+T</kbd>, the **+** beside the tabs, and a double-click on empty tab-bar space do the same. <kbd data-command="new-window">Ctrl+Shift+N</kbd> opens another window. To put a document on a second monitor, use **Window → Move tab to new window**. Its editing history goes with it.

By default the next launch restores the windows, tab order, selected tab, caret and scroll positions, including retained untitled drafts. To change this behavior, open **Settings → Writing** and turn **Restore open windows and tabs at startup** on or off. A missing file is reported while the remaining tabs reopen. <kbd data-command="close-tab">Ctrl+F4</kbd> closes a tab. <kbd data-command="reopen-closed-tab">Ctrl+Shift+T</kbd> reopens the most recently closed saved document where you left it. <kbd data-command="close-window">Alt+W</kbd> closes the window. If any documents still have changes waiting to be saved, the editor identifies them before closing. In the writing area, <kbd data-command="delete-word-or-space">Ctrl+W</kbd> deletes a word and <kbd data-command="new-crumb">Ctrl+N</kbd> appends a crumb or paragraph.

The status line names a file while Pretty Writer™ opens, imports, or exports it. During session restoration it shows which tab is opening and the total number of tabs. When you ask it to recalculate list numbers, it identifies the scope of the calculation. Your usual status returns automatically.

### Fit the writing area to your window

On a wide screen, Pretty Writer™ centers the manuscript and limits its width to 960 pixels. In a narrower window, the manuscript uses all the space between the side panels. If you open a panel or resize the window, the words wrap again. Your selection and your place in the text stay put.

While writing, press <kbd data-command="show-or-hide-navigation">F9</kbd> to show or hide Navigation or <kbd data-command="show-or-hide-synonym-lists">Shift+F9</kbd> to show or hide the synonym lists. You can keep typing in the manuscript without clicking back in the text.

To set your own limit, open **Settings → Writing → Maximum writing area width (pixels)**. Enter a whole number of pixels, or enter zero for **Full pane width**. You can see the result in each open manuscript. Choose **Apply** to keep the width, **OK** to keep it and close Settings, or **Cancel** to restore the previous width.

The setting applies to Writing View and Pretty Text in both writing modes. You can scroll sideways in a wide table or on a long fixed-width line without moving the surrounding prose. Changing the width leaves your saved manuscript and exports unchanged.

## Writing and navigation

In `first—second`, <kbd data-command="word-right">Ctrl+Right</kbd> and <kbd data-command="word-left">Ctrl+Left</kbd> stop on each side of the em dash. A movement through a real blank line uses the configured blank-line height. <kbd data-command="previousTitle">Alt+Up</kbd> and <kbd data-command="nextTitle">Alt+Down</kbd> move to titles, or between crumb titles and bodies. Selecting a title in the outline places it at the beginning of the editing area.

In `north—south`, <kbd data-command="delete-previous-word">Ctrl+Backspace</kbd> just after *south* deletes *south*, leaving the dash. Press it again immediately after the dash to remove the dash itself. <kbd data-command="delete-next-word">Ctrl+Delete</kbd> does the same on the right. Extending word movement with Shift selects to those same boundaries.

On a Mac, **Ctrl** means the physical **Control** key and **Alt** means **Option**. The usual **Command** shortcuts also work for New Window, Open, Save, Save As, Find, Select All, Cut, Copy, Paste, Undo, and Redo. <kbd data-command="settings">Command+,</kbd> opens Settings, <kbd data-command="close-window">Command+W</kbd> closes the current window, and <kbd data-command="quit-pretty-writer">Command+Q</kbd> quits the editor through its normal save confirmation. <kbd data-command="select-by-movement">Control+Shift+Space</kbd> starts movement selection. <kbd data-command="add-bookmark">Control+Shift+B</kbd> adds a bookmark, <kbd data-command="bookmarks">Control+Shift+F7</kbd> opens Bookmarks, and <kbd data-command="cw-search-wrap">Control+Shift+W</kbd> toggles Wrap in Find, leaving Option available for typing special characters. On keyboards whose top row controls media, hold **Fn** for function keys such as <kbd data-command="keyboard-shortcuts">F1</kbd>.

| Shortcut | Action |
| --- | --- |
| <kbd data-command="new-crumb">Ctrl+N</kbd> | Append a crumb and start its body, or start a new paragraph at the end in Generic mode |
| <kbd data-command="copy-lowercase-header">Ctrl+1</kbd> | In Crumb mode, copy the lowercase header without moving the caret, for example `crumb 42` |
| <kbd data-command="select-word-at-caret">Ctrl+2</kbd> | Select the word at the cursor, including internal apostrophes and hyphens |
| <kbd data-command="offline-thesaurus">F7</kbd> | Look up the selected text or the word at the cursor in the offline English thesaurus |
| <kbd data-command="dictionary">Ctrl+Shift+L, D</kbd> / <kbd data-command="dictionary-synonyms">Ctrl+Shift+L, S</kbd> / <kbd data-command="thesaurus">Ctrl+Shift+L, T</kbd> | Open the Merriam-Webster dictionary entry / its synonyms / the thesaurus entry |
| <kbd data-command="copy-crumb">Ctrl+Q</kbd> | Copy the current crumb or paragraph without changing your selection. The copy omits the line break and the collection title |
| <kbd data-command="delete-current-crumb">Ctrl+Y</kbd> | Delete the current crumb or paragraph while writing |
| <kbd data-command="delete-word-or-space">Ctrl+W</kbd> | Delete the selection, word, or space at the cursor |
| <kbd data-command="cancel-writing">Escape</kbd> | Clear the text selection and close Find or Replace when open |
| <kbd data-command="previousTitle">Alt+Up</kbd> / <kbd data-command="nextTitle">Alt+Down</kbd> | Previous / next title in Generic mode, or previous / next crumb title or body |
| <kbd data-command="table-next-cell">Tab</kbd> / <kbd data-command="table-previous-cell">Shift+Tab</kbd> | Inside a table, next / previous cell. Outside tables, <kbd data-command="insert-tab">Tab</kbd> inserts a tab character. |
| <kbd data-command="previous-paragraph">Ctrl+Up</kbd> / <kbd data-command="next-paragraph">Ctrl+Down</kbd> | Previous / next nonblank crumb or paragraph, including across table cells |
| <kbd data-command="line-up">Up</kbd> / <kbd data-command="line-down">Down</kbd> | Previous / next wrapped line, including virtual rows below the file |
| <kbd data-command="line-start">Home</kbd> / <kbd data-command="line-end">End</kbd> | Start / end of the wrapped line |
| <kbd data-command="paragraph-start">Ctrl+Home</kbd> / <kbd data-command="paragraph-end">Ctrl+End</kbd> | Start / end of the current crumb or paragraph |
| <kbd data-command="manuscript-start">Ctrl+Page Up</kbd> / <kbd data-command="manuscript-end">Ctrl+Page Down</kbd> | Start of file / end of last crumb or paragraph |
| Ctrl+Shift with Up, Down, Home, End, Page Up, or Page Down | Select to the corresponding line or file destination. Keep Shift held to extend or shrink from the same starting point |
| <kbd data-command="select-by-movement">Ctrl+Space</kbd> | Preview a movement selection from the cursor. <kbd data-command="movement-accept">Enter</kbd> accepts it |
| <kbd data-command="center-line">Ctrl+Enter</kbd> / <kbd data-command="align-paragraph">Alt+Enter</kbd> | Center the current visual line / place the current crumb or paragraph at the top |
| <kbd data-command="go-to-crumb-number">Ctrl+L</kbd> | Go to a crumb by its header number or, in Generic mode, to a line by its number in the file |
| <kbd data-command="find-plain-text">Ctrl+P</kbd> / <kbd data-command="find-regular-expression">Ctrl+R</kbd> | Start a plain text or regular expression search from the cursor |
| <kbd data-command="insert-symbol">Ctrl+U</kbd> | Open Insert Symbol with the search field focused |
| <kbd data-command="complete-name">F5</kbd> in the writing area | Accept a suggested name ending or open a list of completions |
| <kbd data-command="previous-mention">F6</kbd> / <kbd data-command="next-mention">Shift+F6</kbd> | Previous / next mention of a character, recurring term, or crumb genre |
| <kbd data-command="follow-link-reference-or-mention">Ctrl+Shift+J</kbd> / Ctrl+click | Open the web link, follow the numbered crumb reference, or find the previous mention of the name at that position |
| Ctrl+Shift+click | Find the next mention of the clicked name |
| <kbd data-command="go-back">F2 or Alt+Left</kbd> | Go back to the exact writing position before a jump |
| <kbd data-command="go-forward">Shift+F2 or Alt+Right</kbd> | Go forward in the same history |
| <kbd data-command="next-numbering-warning">F4</kbd> / <kbd data-command="previous-numbering-warning">Shift+F4</kbd> | Next / previous numbering warning, with the expected and actual numbers |
| <kbd data-command="search-visit-history">Ctrl+Shift+3</kbd> / <kbd data-command="search-genres">Ctrl+Shift+4</kbd> | Search Visit history / Genres or Titles |
| <kbd data-command="change-genre-order">Shift+F7</kbd> | Change genre order (name or last number) or title order (document or alphabetical) |
| <kbd data-command="show-or-hide-navigation">F9</kbd> / <kbd data-command="show-or-hide-synonym-lists">Shift+F9</kbd> | Show or hide navigation / synonym lists |
| <kbd data-command="arrange-panels-and-columns">Ctrl+Shift+F10</kbd> | Arrange panels and columns in the current window |
| <kbd data-command="search-characters">Ctrl+Shift+1</kbd> / <kbd data-command="search-recurring">Ctrl+Shift+2</kbd> | Search Characters / Recurring |
| <kbd data-command="next-spelling-issue">F8</kbd> / <kbd data-command="previous-spelling-issue">Shift+F8</kbd> | Next / previous spelling issue |
| <kbd data-command="manuscript-dictionary">Ctrl+Shift+D</kbd> / <kbd data-command="manuscript-statistics">Ctrl+Shift+I</kbd> | Open Manuscript Dictionary / Manuscript Statistics for the current document |
| <kbd data-command="bold">Ctrl+B</kbd> / <kbd data-command="italics">Ctrl+K</kbd> | Toggle bold / italics |
| <kbd data-command="add-bookmark">Ctrl+Shift+B</kbd> / <kbd data-command="bookmarks">Alt+B</kbd> | Add a bookmark / open Bookmarks (Ctrl+Shift+F7 to open on macOS) |
| <kbd data-command="add-selection-as-character">Ctrl+Shift+C</kbd> | Add the selection directly to Characters |
| <kbd data-command="add-selection-as-recurring">Ctrl+Shift+R</kbd> | Add the selection directly to Recurring |
| <kbd data-command="add-word-at-caret-to-dictionary">Ctrl+Shift+F8</kbd> | Confirm adding a flagged word to this manuscript’s dictionary |
| <kbd data-command="insert-divider">Ctrl+Shift+H</kbd> | Insert a divider |
| <kbd data-command="switchManuscriptView">Ctrl+Shift+F9</kbd> | Switch between Writing View and Pretty Text |
| <kbd data-command="regular-text">Ctrl+Shift+K, 0</kbd> / <kbd data-command="main-title">Ctrl+Shift+K, M</kbd> | Apply Regular Text / Main Title |
| <kbd data-command="title-1">Ctrl+Shift+K, 1</kbd> / <kbd data-command="title-2">Ctrl+Shift+K, 2</kbd> / <kbd data-command="title-3">Ctrl+Shift+K, 3</kbd> / <kbd data-command="title-4">Ctrl+Shift+K, 4</kbd> / <kbd data-command="title-5">Ctrl+Shift+K, 5</kbd> | Apply Title 1 through Title 5, in that order |
| <kbd data-command="continue-list">Ctrl+Shift+Enter</kbd> | Request a list continuation |
| <kbd data-command="save">Ctrl+S</kbd> / <kbd data-command="save-as">Ctrl+Shift+S</kbd> | Save / Save As |
| <kbd data-command="undo">Ctrl+Z</kbd> / <kbd data-command="redo">Ctrl+Shift+Z</kbd> | Undo / redo a run of typing, Backspaces, or forward Deletes |
| <kbd data-command="new-window">Ctrl+Shift+N</kbd> / <kbd data-command="close-window">Alt+W</kbd> | Open a new window / close the current window from the writing area |
| **Menu** or **Shift+F10** | Open the [right-click menu](#right-click-menu) at the caret or on the selected object |
| <kbd data-command="commandPalette">Ctrl+Shift+P</kbd> | Open the [Command Palette](#command-palette). The Mac default is Command+Shift+P |
| <kbd data-command="settings">Ctrl+,</kbd> / <kbd data-command="file-menu">F10</kbd> / <kbd data-command="keyboard-shortcuts">F1</kbd> | Settings / File menu / keyboard shortcut editor |
| <kbd data-command="correct-word-at-caret">Ctrl+.</kbd> | Choose a spelling correction for the word at the caret |

Press <kbd data-command="settings">Ctrl+,</kbd> to open **Settings**. **Writing → Appearance** follows the desktop or uses your choice of Light or Dark. The menu bar groups related commands under File, Edit, Insert, Table, View, Format, Navigate, Tools, Window, Settings, and Help. Toolbar controls select a font, its size, bold, italics, a paragraph style, and a divider. A new installation uses 14-point Noto Serif on BSD and Linux, Georgia on Windows, and Charter on macOS, with a system serif fallback. To open a menu button beside Characters or Recurring, focus it and press <kbd data-command="panel-actions">Space, Enter, or Down</kbd>. Escape closes an open menu.

A faint tint of your desktop accent color follows the current crumb or paragraph across all its wrapped lines. When another window becomes active, the writing area turns a softer gray. You can use the panels or search field and keep the active writing colors. Change the writing font and size in **Settings**. The middle of the status bar links to **Read Alfredo Llaquet-Alsina’s Crumbs at TheCrumbs.org**. In a narrow window or during a movement command, the writing status takes that space. You can also reach the site through **Help → Open TheCrumbs.org**.

**Settings → Writing → Use smart punctuation** starts on. Straight quotes take opening, closing, or apostrophe form in context. For example, typing `don't` produces `don’t`, `north--south` produces `north—south`, and `Wait...` produces `Wait…`. The conversion finishes when you move the caret, even if you press Left immediately after typing the punctuation. Editing a pending sequence with Backspace recalculates it. Pasted punctuation and literal code blocks keep the characters you supplied.

Consecutive typing forms one undo step, including spaces, pauses, automatic punctuation, and live saves. Repeated presses of <kbd data-command="delete-previous">Backspace</kbd> or of <kbd data-command="delete-next">Delete</kbd> each form one step as well. Moving the cursor, pressing <kbd data-command="paragraph-break">Enter</kbd>, pasting, or switching between typing and deletion starts another step.

**Settings → Writing → Copy deleted text to the clipboard** starts off. Turn it on to copy a selection you delete, a word you remove with <kbd data-command="delete-word-or-space">Ctrl+W</kbd>, or a whole crumb or paragraph you remove with <kbd data-command="delete-current-crumb">Ctrl+Y</kbd>. Backspacing through `goose` one character at a time keeps your previous clipboard entry. Holding down <kbd data-command="delete-next">Delete</kbd> does the same. **Cut** always copies. With deletion copying enabled, pasting over a selection puts the displaced passage on the clipboard, and Replace All collects the passages it replaces in document order. Your choice carries over when you upgrade.

Undo immediately after <kbd data-command="new-crumb">Ctrl+N</kbd> returns the cursor, selection, and view to where they were before you added the new crumb or paragraph. Redo takes you back to the new writing position.

Hover over **Characters**, **Recurring**, **Visit History**, **Genres**, or **Titles** to see the shortcuts for the list. The headings and their search fields show one action per line with its shortcut in bold. Selecting a title in **Titles** brings it to the first line of the editing area. For example, <kbd data-command="add-selection-as-recurring">Ctrl+Shift+R</kbd> adds selected text to Recurring and <kbd data-command="search-recurring">Ctrl+Shift+2</kbd> searches it.

**Visit History** shows crumb titles or the opening words of paragraphs. An empty crumb title appears as *Untitled*. Choose an entry to return to the cursor position you last used there.

### Right-click menu

Suppose you’re halfway through a sentence and spot the wrong picture farther down the page. Right-click that picture and choose **Edit Image…**. You can leave the caret in your sentence. To open the same menu at the caret or on a selected picture, press **Menu** or **Shift+F10**. Press **Escape** to close the menu and return to the same place with your selection intact.

Right-click inside selected text to work on the whole selection. Right-click a word outside it to **Cut** or **Copy** that word. **Paste** replaces the selection if you clicked inside it. Elsewhere, **Paste** inserts the clipboard contents where you clicked. **Undo** and **Redo** always apply to the active manuscript.

| Where you click | What you can do |
| --- | --- |
| Word or selection | Apply bold or italics, create a hyperlink, look up a word in the offline thesaurus, or add a name to Characters or Recurring. For a misspelling, choose a suggested correction or add the word to the manuscript dictionary. |
| Paragraph or title | Add a bookmark or copy the passage’s address. In Generic mode, change the paragraph style or renumber the list you clicked. |
| Crumb | Copy that crumb or its lowercase header, even with the caret in another crumb. |
| Link | Open the link, copy its address, or choose **Edit Hyperlink…**. On a named link, **Remove Hyperlink** keeps the displayed words and their emphasis. A web address typed directly has no separate link to remove. |
| Picture or divider | Edit the picture, copy its stored address, or choose **Delete Image** to remove the picture from the manuscript. The picture file stays on disk. A divider has its own commands to change the line style or delete the divider. |
| Table | Open **Table** to work on the row or column you clicked. On a shared border, the menu offers commands for the entire table. If you click a link or picture in a cell, its commands appear first. |
| Fixed-width block | Change the language, copy the contents, convert the block to regular text, or delete it. Link and picture references inside the block are ordinary text. |
| Blank line or space below the end marker | On a blank line you can insert content. Below the end marker you can search or select the manuscript. Opening or dismissing the menu adds no blank lines. |

In Writing View, **Copy** puts both formatted text and plain text on the clipboard, whether you use **Edit → Copy**, <kbd data-command="copy">Ctrl+C</kbd>, the right-click menu, or the Command Palette. In Pretty Text, **Copy** includes the literal formatting marks. Read-only Pretty Text also lets you select all, find text, start editing, or return to Writing View. Choose **Edit Pretty Text** to cut or paste source text. Choose **Done Editing** to make the source read-only again.

### Command Palette

Choose **Tools → Command Palette…** or press <kbd data-command="commandPalette">Ctrl+Shift+P</kbd>. The Mac default is **Command+Shift+P**. You can change the shortcut in [Keyboard Shortcuts](#keyboard-shortcuts), which opens with <kbd data-command="keyboard-shortcuts">F1</kbd>.

Start typing the part you remember. Try `picture` for **Image…** and **Edit Image…**, `hyperlink` to create or edit a link, `column width` for **Table → Change Column Width…**, or `monospace` for fixed-width blocks. You can type part of a menu name, leave off accents, and use any combination of capitals and lowercase letters.

The palette shows the current view above the search field. Each result shows where the command works and any shortcuts you’ve assigned, including every step of a sequence. Commands you can use here come first. Select a dimmed command to see why it’s unavailable. For example, to change a column’s width, place the caret in a cell in that column before opening the palette.

Use **Up** and **Down** to choose a result. Press **Enter**, double-click the result, or choose **Run**. For example, select the words *the ferry schedule* in the manuscript and run **Hyperlink…**. The dialog opens with *the ferry schedule* in **Linked words**. If the manuscript closes or the selection changes before the command can use it, Pretty Writer™ stops and explains what changed. **Escape** closes the palette without running a command.

With the search field empty, up to ten recently used commands that work here appear in bold at the top. The rest are in alphabetical order, with unavailable commands last. Pretty Writer™ remembers your recent commands on this computer when you quit.

**Switch Manuscript View** shows where the [Format menu shortcut](#editing-pretty-text-directly) will take you. **Show Writing View** and **Show Pretty Text** always go to the named view, even when you assign each a shortcut of its own.

### Keyboard shortcuts

**Settings → Keyboard Shortcuts…**, **Help → Keyboard Shortcuts…**, and <kbd data-command="keyboard-shortcuts">F1</kbd> open the same editor. Search by command, record a key in **Find by Shortcut**, or filter to **Changed** or **Unassigned** commands. Each row shows the current and original shortcuts and where the command works.

1. Double-click the binding to replace. Press a combination, for example Ctrl, Shift, and K together. For a sequence, release those keys, choose **Add Step**, then press the next key. A binding can contain one to four steps. The comma in `Ctrl+Shift+K, B` means “then.” The recorder accepts Tab, Enter, and Escape, and waits while you decide on the next step.
2. Choose **Use Shortcut**. **Add Alternate** gives a command another binding. **Clear** removes the selected binding. The editor identifies conflicts whenever the same keys could trigger two commands in the same place. **Reassign** removes the conflicting assignments. A first step can serve many sequences with different subsequent steps. If you give that first step to a command by itself, the editor lists the affected sequences.
3. **Restore Default** restores an individual binding. **Restore All Defaults…** shows how many commands would change. **Apply** updates all open windows and saves the assignments for your account. **Cancel** discards pending edits.

Context matters. <kbd data-command="cw-search-recent">Alt+Down</kbd> opens Recent Searches while Find has keyboard focus. In the manuscript, <kbd data-command="nextTitle">Alt+Down</kbd> goes to the next title, even if the search bar is visible. Ordinary typing keys can also be assigned. The editor explains what that means in the chosen context. During a sequence, the status bar shows the available next keys. Menus show the current preferred binding, and hints include alternates.

### Insert a Unicode symbol

Press <kbd data-command="insert-symbol">Ctrl+U</kbd> to open **Insert Symbol**. Search for `outline heart`, `music`, a symbol itself, or a code point such as `U+2661`. The grid includes emoji, colored shapes such as 🔴 and 🔵, arrows, mathematics, music, and punctuation. Search for `red circle` or `blue circle` to find the colored dots. Double and single guillemets can be typed or pasted as ordinary punctuation. The preview shows the symbol in your writing font, along with its name and code point.

<kbd data-command="symbolSearch">Alt+S or Ctrl+F</kbd> focuses Search. <kbd data-command="symbolTheme">Alt+T or Ctrl+T</kbd> opens the theme selector. Press <kbd data-command="symbol-grid-focus">Down</kbd> to enter the grid and browse with the arrows. <kbd data-command="symbolInsert">Enter</kbd> or a double-click inserts the symbol and closes the window. <kbd data-command="symbol-keep-open">Ctrl+Enter</kbd> inserts it and keeps the window open. <kbd data-command="symbolFavorite">Ctrl+D</kbd> toggles a favorite, and <kbd data-command="dialog-close">Escape</kbd> closes the window. Your favorites and recent symbols are available in every document on the same computer. Each symbol is ordinary text you can undo in one step. [Catalog and Unicode data notice](data/symbols.tsv)

### Arrange panels and columns

Use **View → Arrange Panels and Columns** or <kbd data-command="arrange-panels-and-columns">Ctrl+Shift+F10</kbd> in a window with adjustable panels or columns. Select one, press **Space** to show or hide it, and use the move and size controls to adjust it. The editor remembers the arrangement for each kind of window on that computer. It also remembers the size of a floating window. If you use Krohnkite to tile two editor windows, each fits the space the window manager gives it.

**View → Restore Default Layouts** returns panels and columns to their original arrangements in all windows. Your writing preferences are stored separately.

### Live movement selections

Press <kbd data-command="select-by-movement">Ctrl+Space</kbd> in the writing area. Type a movement, add an optional count **after** it, and press <kbd data-command="movement-accept">Enter</kbd> to keep the selection. The status bar shows the command. Each keystroke previews the selection from your original cursor position. For example, `j` selects into the next file line. Add `2` to select into the second line, or press <kbd data-command="movement-backspace">Backspace</kbd> to go back to one. <kbd data-command="movement-cancel">Escape</kbd> restores the original cursor and selection. You can correct an incomplete command or change a search that found nothing before pressing <kbd data-command="movement-accept">Enter</kbd>.

| After Ctrl+Space | Selection destination |
| --- | --- |
| `j` / `k` | Next / previous physical line, at the same character column when it fits |
| `gj` / `gk` | Next / previous wrapped row, at the same horizontal position when it fits |
| `h` / `l` | One character left / right |
| `w` / `b` / `e` | Start of next word / start of a word backward / through the end of a word |
| `W` / `B` / `E` | Same word movements, treating each run of non-whitespace as a word |
| `0` / `^` / `$` | Beginning / first nonblank / end of the physical line |
| `gg` / `G` / `G42` | First line / last line / physical line 42 |
| `f-` / `t-2` | Through the next hyphen / up to the second hyphen. `F` and `T` search backward |
| `;` / `,` | Repeat the last accepted character find in its original / opposite direction |
| `qtext` / `Qtext` | Through the entire next / previous literal phrase, ignoring case |

After `q`, typing `t` finds the next *t*. Typing `h` extends the query to *th*. Add `*2` to preview the second occurrence, then press <kbd data-command="movement-accept">Enter</kbd> to accept. `Qth*2` selects through the second preceding *th*. Escape a literal asterisk with `\*`, as in `qprice\*2` to find the literal text `price*2`. Use `\\` for a literal backslash. Character finds such as `t-2` can cross paragraph or crumb boundaries.

## Find and replace

<kbd data-command="find-forward">Ctrl+F</kbd> searches forward from the cursor. <kbd data-command="find-backward">Ctrl+G</kbd> searches backward from the same starting point. In a plain text search, typing immediately selects and centers the nearest match in that direction. As you type more letters, the search still starts where you first placed the cursor. <kbd data-command="next-search-match">F3</kbd> repeats the search in the original direction. <kbd data-command="previous-search-match">Shift+F3</kbd> reverses it for one match.

<kbd data-command="find-and-replace">Ctrl+H</kbd> opens Find and Replace. Press it again to switch between **Find** and **Replace with**. You can replace plain text or text matched by a regular expression. **All…** previews the affected lines with before-and-after examples. **Apply all** makes the changes, and a single Undo reverses them.

| Find and Replace controls | Action |
| --- | --- |
| <kbd data-command="find-plain-text">Ctrl+P</kbd> / <kbd data-command="find-regular-expression">Ctrl+R</kbd> / <kbd data-command="go-to-crumb-number">Ctrl+L</kbd> | Plain text / regular expression / number navigation for the current mode |
| <kbd data-command="cw-search-case">Ctrl+M</kbd> / <kbd data-command="cw-search-word">Ctrl+W</kbd> / <kbd data-command="cw-search-wrap">Alt+W</kbd> | Toggle match case / whole words / wrap |
| <kbd data-command="cw-search-recent">Alt+Down</kbd> | Open and focus recent searches while the Find panel has keyboard focus |
| <kbd data-command="activate-find-field">Enter</kbd> / <kbd data-command="reverse-find-field">Shift+Enter</kbd> in the query | Continue in the opening / opposite direction |
| <kbd data-command="cw-search-close">Escape</kbd> in Find / <kbd data-command="cancel-writing">Escape</kbd> in the writing area | Close the search bar and clear the text selection |

Search starts case-insensitive, with wrap enabled. Regular expressions prefer the shortest match by default. For example, `“.*”` finds one quoted passage on a line, and `(?-U)“.*”` allows a match through the last closing quote. Recent queries include their search options. [PCRE2 syntax](https://www.pcre.org/current/doc/html/pcre2syntax.html) · [Pattern guide](https://www.pcre.org/current/doc/html/pcre2pattern.html)

To reorder a matched date, choose regular expression search and enter `(\d{4})-(\d{2})-(\d{2})`. In **Replace with**, `\3/\2/\1` changes `2026-12-07` to `07/12/2026`. Named groups such as `(?<year>\d{4})` can be referred to as `\g<year>`. Check the preview before applying a replacement to the whole manuscript. Find in Pretty Text searches its literal marks. To replace literal source text there, first choose **Edit Pretty Text**.

## Characters, Recurring, and spelling

Select a word or phrase in one paragraph. **Tools → Add selection as character** (<kbd data-command="add-selection-as-character">Ctrl+Shift+C</kbd>) adds it to Characters. The next command, **Add selection as recurring** (<kbd data-command="add-selection-as-recurring">Ctrl+Shift+R</kbd>), adds it to Recurring. Each command reveals its list, selects the entry, and shows it as the first visible row in its existing list order. You can keep typing in the manuscript. Selecting a bold **Nora Vale** in Writing View adds the visible name. Selecting `◂Nora Vale▸` in Pretty Text includes the triangles. An existing name or synonym in the chosen list is recognized when you invoke the command again. <kbd data-command="add-word-at-caret-to-dictionary">Ctrl+Shift+F8</kbd> shows the flagged word at the caret and asks whether to add it to this manuscript’s dictionary. **Add** accepts that spelling throughout this manuscript. **Cancel** or Escape leaves it untouched.

In Crumb mode, **Tools → Shuffle genres** gives the alphabetical view a random order for this manuscript during this session. Filtering, changing tabs, and switching to numerical order and back preserve that order. Clear the option to restore the alphabetic list. Selecting it again draws a fresh order. Crumb and genre numbers stay as written.

**View → Characters** shows or hides the Characters list. Its initial state is hidden in Generic mode and shown in Crumb mode. Each mode remembers its own choice. One right-click on a character or recurring term opens that entry’s menu, even if a different entry is selected or the writing area has focus. From the menu you can edit or delete the entry, find every occurrence, or insert one of its names at the writing caret. Titles, genres and visit history offer the operations that apply to those entries.

Use <kbd data-command="search-characters">Ctrl+Shift+1</kbd> for **Search Characters** or <kbd data-command="search-recurring">Ctrl+Shift+2</kbd> for **Search Recurring**. Type part of any name in an entry. The first match is highlighted, and all entries stay visible. <kbd data-command="panel-up">Up</kbd> and <kbd data-command="panel-down">Down</kbd> move between matches. From the search field or the list, <kbd data-command="terms-find">Enter</kbd> finds passages containing any of the entry’s names. To insert at the manuscript caret, press <kbd data-command="terms-insert">Ctrl+Enter</kbd>, left-click the entry, or choose **Insert at caret** from its sidebar menu. A single name goes straight into the text. With several names, click the one you want or use the arrow keys and <kbd data-command="completion-accept">Enter</kbd>. <kbd data-command="completion-dismiss">Escape</kbd> closes the choice and returns you to the same place. Finding or inserting clears the sidebar search field.

Press <kbd data-command="terms-add">Insert</kbd> to add an entry. If you’ve selected text in the document, it appears in the new entry, selected so you can edit or replace it. Otherwise the field opens blank. <kbd data-command="accept-options">Enter</kbd> saves the entry, <kbd data-command="terms-edit">F2</kbd> edits an existing one, and <kbd data-command="terms-remove">Delete</kbd> removes it after confirmation.

On a compact Mac keyboard, <kbd data-command="terms-add">Control+I</kbd> opens Add from either the Characters or Recurring search field or list. **Backspace** (labeled **Delete** on many Macs) removes the selected entry from a list of names, bookmarks, or dictionary words. In a text field it deletes the preceding character.

The right panel works the same way. <kbd data-command="search-visit-history">Ctrl+Shift+3</kbd> searches **Visit history**, and <kbd data-command="search-genres">Ctrl+Shift+4</kbd> searches **Genres** or **Titles**. Choose a visit or title to go to its passage. In **Genres**, press <kbd data-command="append-genre">Enter</kbd> to write the next crumb in the highlighted genre, or <kbd data-command="genre-mentions">Ctrl+Enter</kbd> to see every mention of that genre in the document.

In a sidebar, Bookmarks, or Insert Symbol, a filled search field shows a **Clear Search** button. From the keyboard, select all (**Ctrl+A**, or **Command+A** on a Mac) and press **Backspace** to clear the field and keep focus there.

Each group of names occupies one line in its `.pretty.characters.txt` or `.pretty.recurring.txt` companion file. The first name sets the alphabetical order. For example, `"Fox, Captain", Red Fox, Captain Fox` gives one character three names. Use double quotes around a name that contains a comma. In Add or Edit, **Exclude from autocomplete** turns off automatic and on-demand <kbd data-command="complete-name">F5</kbd> suggestions for that entry. You can still find, underline, and insert its names, and spell check continues to accept them. That preference travels with the list.

Suppose *María* is the only name in your lists that begins with `Mar`. In Writing View, type `Mar` just before a comma. You’ll see `María,` with the caret after the `r`. The two suggested letters, `ía`, appear in the same dim color as a proposed list number. Press <kbd data-command="complete-name">F5</kbd> to accept them. The letters take on the color of your writing and stay in place, even if the name wraps to the next line. One <kbd data-command="undo">Ctrl+Z</kbd> leaves `Mar,`.

To dismiss a suggestion, press <kbd data-command="cancel-writing">Escape</kbd> or move the caret elsewhere. Until you accept the ending, the manuscript still reads `Mar,`. That’s what you’ll find, copy, save, back up, and export. Suggested letters never enter your word count.

Automatic completion starts after three characters by default. A letter or digit immediately after the caret blocks the suggestion. When several names fit, <kbd data-command="complete-name">F5</kbd> opens a list. Choose with the arrows and <kbd data-command="completion-accept">Enter</kbd>, or dismiss the list with <kbd data-command="completion-dismiss">Escape</kbd>. **Settings → Terms** controls completion for each list independently (**Automatic**, **On demand**, or **Off**), its minimum prefix length, and underline color. Each list also has an underline setting (**All mentions**, **Current group only**, or **Off**).

Put the cursor on or immediately after a name. <kbd data-command="previous-mention">F6</kbd> finds the previous mention under any name in the same entry. <kbd data-command="next-mention">Shift+F6</kbd> finds the next. When a name belongs to several entries, you can choose which one to follow. <kbd data-command="follow-link-reference-or-mention">Ctrl+Shift+J</kbd> or **Ctrl+click** follows a numbered reference such as `Cranolo 200` in Crumb mode, or goes to the previous mention of a name in either mode. **Ctrl+Shift+click** goes forward. On a Mac, **Command+click** and **Command+Shift+click** also work. Jumps stop at the first or last mention. <kbd data-command="go-back">Alt+Left or F2</kbd> returns you to where you were writing, even if you clicked a word several lines away. <kbd data-command="go-forward">Alt+Right or Shift+F2</kbd> moves forward again.

Names match regardless of capitalization or the use of curly or straight apostrophes. A longer name covers a shorter name inside the same mention. If you’ve listed both `Inspector Goose` and `Goose`, “Inspector Goose saluted a goose” has two matches. The results, underlines, and navigation all follow this rule. Each result shows the matched text in bold in its surrounding passage. Hover over any column in an **Occurrences** row to read its whole paragraph or crumb. The hint wraps to about 70 characters per line and bolds every match for the selected term, including its other names. For a very long paragraph, move the pointer into the hint and scroll to read the rest. In Crumb mode you can follow or find a genre such as *Night Audit* anywhere it appears. Genres use the underline setting for **Recurring** and stay out of autocomplete.

American English spell check uses the Hunspell en_US dictionary and is on by default. Press <kbd data-command="correct-word-at-caret">Ctrl+.</kbd> on a misspelled word, select a suggestion with the arrow keys and press **Enter** to replace that occurrence, or **Escape** to leave it alone. In Generic mode it checks all ordinary prose, even a line that looks like a numbered crumb header. Press <kbd data-command="next-spelling-issue">F8</kbd> to review a possible mistake. Choose a suggestion, replace one or all occurrences, ignore the word once or throughout the document, or add it to the dictionary. <kbd data-command="manuscript-dictionary">Ctrl+Shift+D</kbd> opens **Manuscript Dictionary** for the current document. Its `.pretty.dictionary.txt` companion file holds one word per line, and capitalization doesn’t affect matching.

Spell check accepts complete names in **Characters** and **Recurring**, as well as complete genre names in Crumb mode. To recognize a shorter name on its own, add it as another name in the entry. Straight and curly apostrophes both work in contractions such as `I’m`. Adding `Hedberg` also accepts `Hedberg’s` and `Hedberg's`. Web addresses are skipped. Use <kbd data-command="settings">Ctrl+,</kbd> to open Settings and switch spell check on or off.

### Links, word selection, and dictionaries

Web addresses appear underlined. **Ctrl+click** opens a link in your browser (**Command+click** also works on a Mac). With the cursor on the address, press <kbd data-command="follow-link-reference-or-mention">Ctrl+Shift+J</kbd>, or choose **Open Link** from the writing area’s context menu. An address starting with `www.` opens using HTTPS. A sentence-ending comma or period stays in the prose. A closing parenthesis that belongs to the address stays with the link.

Double-click or press <kbd data-command="select-word-at-caret">Ctrl+2</kbd> to select a word. In `notwithstanding—not`, either word can be selected separately, and clicking the em dash selects the dash itself. Internal punctuation stays with words such as `O’Brien` and `well-read`.

Press <kbd data-command="offline-thesaurus">F7</kbd> to look up the selection or the word at the cursor in the offline English thesaurus. Scroll through the alternatives by meaning, choose one with the arrow keys, and press <kbd data-command="thesaurusReplace">Enter</kbd> to replace the original wording in one undo step. <kbd data-command="thesaurus-copy">Ctrl+C</kbd> copies the alternative, <kbd data-command="thesaurusQuery">Ctrl+L</kbd> looks up another word, and <kbd data-command="dialog-close">Escape</kbd> closes the window. For a word such as `doctor`, choose the meaning you intend before picking an alternative.

Select a phrase or put the cursor on a word. Press <kbd data-command="dictionary">Ctrl+Shift+L, D</kbd> for the dictionary, <kbd data-command="dictionary-synonyms">Ctrl+Shift+L, S</kbd> for the entry’s synonyms, or <kbd data-command="thesaurus">Ctrl+Shift+L, T</kbd> for the thesaurus. Release the first combination before pressing the second key. You can also choose a destination under **Tools → Look Up in Merriam-Webster**. These commands send the selected term to Merriam-Webster. The built-in thesaurus and spelling tools work offline.

## Statistics and daily count

<kbd data-command="manuscript-statistics">Ctrl+Shift+I</kbd> opens **Manuscript Statistics**. It shows the number of crumbs or nonblank paragraphs, the total word count, and the average words per crumb or paragraph to two decimal places. <kbd data-command="statistics-copy">Ctrl+C</kbd> copies all three figures with their labels and your usual thousands separators.

In Crumb mode the daily counter tracks how many of today’s new crumbs remain. In Generic mode it shows the net change in words. Pretty Writer™ remembers each document’s counts on this computer between sessions. A new local date starts a new count. To set a starting figure, open **Tools → Set Today’s Count**, enter the value, and press <kbd data-command="set-count">Enter</kbd>. **Reset to Zero** fills in zero for you to confirm. Generic mode accepts negative numbers. Further edits, including Undo, count from the figure you set.

## Bookmarks and saves

To save automatically as you write, turn on **Save live while typing** in **Settings → Writing**. Use **Save interval (seconds)** to choose how often to save. You can save immediately with **File → Save** or <kbd data-command="save">Ctrl+S</kbd>. Live saving starts enabled. The default interval is 300 seconds (five minutes).

<kbd data-command="add-bookmark">Ctrl+Shift+B</kbd> bookmarks the current line. Choose a category and give the bookmark a name, or press <kbd data-command="bookmark-store">Enter</kbd> to use the next number in the last category. <kbd data-command="bookmarks">Alt+B</kbd> (Ctrl+Shift+F7 by default on macOS) opens your bookmarks as a searchable tree or list. Each one shows its line number and crumb title or the start of its paragraph. A category with one bookmark opens that bookmark directly. Insert a paragraph above a bookmarked line 200 and the bookmark moves to 201. Delete the bookmarked line and it points to the following line. At the end of the file it moves to the last remaining line, or line 1 in an empty document. Undo and Redo move bookmarks with the edit. To move one deliberately, place the manuscript caret at its new paragraph or crumb, open Bookmarks, select the bookmark, and choose **Move**. Its name and category stay the same. Hover over any button for an explanation.

For `Harbor.pretty.txt`, bookmarks live in `Harbor.pretty.bookmarks.json` beside the manuscript. Context from the surrounding writing helps locate a passage after editing in another program. If those clues disappear, the editor uses the nearest valid saved line. **Save As** carries bookmarks, Characters, Recurring, and the spelling dictionary to the new filename.

**Compare with Startup Backup** opens a read-only view of the paragraphs that have changed since this file was opened. The backup appears on the left and your current text on the right. Use <kbd data-command="backup-next">F3</kbd> and <kbd data-command="backup-previous">Shift+F3</kbd> to move through changes, <kbd data-command="backup-reload">F5</kbd> to compare again after editing, or <kbd data-command="dialog-close">Escape</kbd> to close the comparison.

Pretty Writer™ makes a dated backup beside each named manuscript when you open it if **Make a backup before editing** is on. When you close a tab, close a window, or quit, **Unsaved Changes** lists the manuscripts that still need to be saved. **Save and Close** is the default choice.

- **Save and Close** saves your latest edits, then closes the manuscript. An untitled manuscript needs a filename when you close its tab. When you close a window with **Restore open windows and tabs at startup** turned on, the dialog lists the untitled manuscripts that will reopen as drafts. If you cancel the filename dialog or a save fails, your manuscript stays open.
- **Discard and Close** keeps the last successful save of a named manuscript, including any edits already saved while you typed. An untitled draft you discard will not reopen. If you edit a manuscript after the dialog opens, Pretty Writer™ keeps the manuscript open so you can review the new edits.
- **Keep Editing** returns you to the same place in your manuscript and keeps any text you selected. Pressing **Escape** or closing the dialog has the same effect.

If a named manuscript changes in another application, Pretty Writer™ preserves that application’s changes. A notice identifies the manuscript and tells you whether Pretty Writer™ saved a recovery draft. Choose **File → Save As** and enter a different filename to keep your own edits. After an unexpected exit, Pretty Writer™ reopens available recovery drafts. Choose **File → Save As** to give a recovered draft a name.

## About the Author

Alfredo Llaquet-Alsina is a BSD enthusiast and a writer. His literary work is freely available at [www.TheCrumbs.org](https://www.thecrumbs.org/).

## Nerd Section

A live save becomes due one configured interval after the first unsaved edit. The editor then looks for a 300-millisecond pause. After five more seconds of continuous input it saves between completed edits. Each open manuscript has its own queue. The worker writes the text and matching companion data it received for that revision. Only a successful write can mark that revision saved. See [DocumentStore](src/qt/documentstore.cpp) and the [regression checks](tests/regression/).

Pretty Writer™ forked [Crumb Writer 4.1.3](https://github.com/AlfredoLlaquet/crumbwriter) at commit [2e1e85d](https://github.com/AlfredoLlaquet/crumbwriter/commit/2e1e85d82920cf66d398d7a0b4e84593e95b0a38). The reader guide, examples, and package instructions on this branch apply to Pretty Writer™. Development and test builds come from `development`. The [Pretty Text v2 reference](docs/Pretty-Text-Format.txt) documents the exact notation. The [maintenance guide](BETTER_AGENTS.md) records decisions, history, test procedures, and the source map.

### Source and testing

The C core recognizes crumb records, counts words, and provides storage and platform file operations. The Qt 6 Widgets editor uses C++17. A manuscript session owns its editing and saving state. Pretty Text parsers supply the editor, outline, table layout, and document converters. The package builds the embedded README, format guide, icons, and license notices into the application for offline use. The resource list is `data/prettywriter.qrc`.

The editor measures the writing area in logical pixels after the frame, visible panels, and scrollbar take their space. It splits any surplus between the left and right margins and keeps the normal text padding inside the limit. The editor uses the same picture rectangle for drawing, mouse selection, and caret movement. The space reserved around a wrapped image scales with the regular writing font, even beside a title.

Writing View keeps a map between visible text and the manuscript positions that produced it. The caret, selection, mouse, input method, and accessibility service all use that map. Formatting marks take up no space. A picture occupies one selectable position. Fixed-width blocks keep their literal text. Pretty Text shows the underlying manuscript. Both views share one Undo history.

The menu bar, keyboard shortcuts, right-click menu, and Command Palette share a command registry. A command keeps its identifier when its label changes from **Copy crumb** to **Copy paragraph**. The palette stores those identifiers under `commands/recent` in the account’s `settings.ini`. It filters that history for the current editing position. During a search, each availability group lists exact command names first, then matches at the start of words, then matches inside words. The full menu path breaks ties.

For a name suggestion, the editor adds the ending to a temporary copy of the visible text. Qt’s `QTextLayout` shapes the typed letters and the proposed ending together and decides where the word wraps. The editor applies the dim color when it paints the suggested letters. Paragraphs, titles, and table cells all use this method, including when text wraps around pictures. Acceptance puts the ending in the manuscript without changing the shape or position of the letters.

Proposed list numbers and name endings use the same contrast calculation against the paper behind the text. The editor uses the theme’s suggestion color when its contrast reaches 4.5:1 and stays at or below 85% of the writing contrast. Otherwise the editor blends the writing color toward the paper. The target is two-thirds of the way from 1:1 to the writing contrast. When the writing reaches 6:1, the suggestion keeps at least 4.5:1. The link at the bottom of the window uses the theme’s link color whenever it reaches 4.5:1 against the footer. Otherwise the editor selects a readable foreground color.

The title font belongs to the application preferences. Pretty Text stores the title level and the emphasis marks. The document converters read those marks and apply the regular and title fonts independently of the active view. DOCX and ODT name the font families in the document styles. HTML declares them on the body and headings. PDF export checks the permissions on the font faces it needs for titles.

The BSD-compatible Makefile and CMake both build the editor and its C and Qt test suites. `prettywriter --version` reports the application version. An installed `prettywriter --smoke-test` checks a visible window, bundled resources, the Unicode catalog, syntax languages, English spelling and thesaurus data, PDF export and extraction, Unicode filenames, byte-preserving backups, writing, and companion data. Run GUI tests in a graphical session with functioning native keyboard focus. The GitHub development build workflow, sources, and release recipes are available for inspection. [Build and test workflow](https://github.com/AlfredoLlaquet/prettywriterapp/blob/development/.github/workflows/check.yml) · [Source tree](https://github.com/AlfredoLlaquet/prettywriterapp/tree/development)

The [manuscript regression workflow](.github/workflows/regression.yml) runs separately from the FreeBSD package build. It compares each editing action with a recorded expectation, tests exported documents with independent readers, and generates new editing sequences. Each run keeps the initial manuscript, the random seed, and the actions. A failure records the first difference between the expected and observed editor states. The [command inventory](tests/regression/command-coverage.tsv) lists each command and the project responsible for testing it.

### Runtime dependencies and platform support

Qt 6 Core, Gui, Widgets, Network, and Xml provide the application framework. KDE Syntax Highlighting supplies code definitions. GLib and libarchive support storage and interchange. Hunspell supplies American English spelling, and MyThes reads the English thesaurus. PDF import requires Poppler’s `pdftotext`. The native editor can use X11 or Wayland on FreeBSD and Linux. Install fonts with the glyph coverage your writing needs. The FreeBSD package declares its runtime dependencies so `pkg` can obtain them.

The repository also contains release recipes for OpenBSD 8.0 on amd64, x86_64 Linux in Flatpak, x64 Windows, and a universal macOS application. The Linux recipe uses the KDE 6.11 runtime and the application ID `org.thecrumbs.PrettyWriter`. The Windows recipe targets Windows 10 version 1903 or later and Windows 11, with x64 emulation on Windows 11 on Arm. The macOS recipe builds on Apple silicon and Intel with a macOS 15 deployment target. The 0.7.0 development package is for FreeBSD 15.1 on amd64.

### Plain text file format

Pretty Writer™ saves documents in both modes as **UTF-8 without a byte order mark (BOM)**. UTF-8 keeps accents, curly quotes, and symbols such as ♫ in the text itself. If you open a UTF-8 file that begins with a BOM, the editor omits that mark the next time it writes the file. The startup backup preserves the original bytes, including any BOM.

One physical line holds an ordinary paragraph in Generic mode or a piece in Crumb mode. A fixed-width block has its own pair of boundary lines. A Pretty Text table can require several physical lines for each logical row, plus lines for borders. Ordinary prose wraps to the width of the writing area on screen. Resizing the window never inserts line breaks into the file. Deliberate blank lines survive wherever you put them, including before the first paragraph and after the last. A final line ending is optional. Saving preserves existing line endings where possible, and an empty document saves as an empty file.

A fixed-width opening and closing each occupy 100 Unicode code points. Both begin with an ordinary space. A language name of up to 95 code points begins after the heavy stroke and opening bracket. Only the exact padding described in the [Pretty Text v2 specification](docs/Pretty-Text-Format.txt) identifies an opening. With ordinary pairing, a closing line matches the most recent unmatched opening. A matched outer pair owns the lines it encloses.

When pairing alone would change which lines belong to a block, the editor puts `@block-lines=N` on the preceding line. The count applies only when the opening follows immediately and the exact closing line follows the stated number of physical body lines. Zero means an empty body. One blank line counts as one. An invalid count is ordinary manuscript text. The editor updates the count in the same undo step as the writer’s edit.

The first line determines the mode. A `//` outside a web address switches the editor to Crumb mode. All other first lines, including a blank line or `https://www.thecrumbs.org/`, select Generic mode. To open an older collection that begins with `Crumb 1:` in Crumb mode, insert the collection title and `//` before that first header. The mode updates as you edit and appears at the right end of the status bar.

### Reproducing word counts

To reproduce the count yourself on FreeBSD, Linux, or macOS, run the command below. On line 1, `sed` replaces the first literal `//` with a space. On every line, it replaces each em dash and each nonoverlapping ` / ` with a space. Then `wc -w` counts the words. For the first crumb alone, remove the collection title and its `//` separator before applying the last two substitutions to that line.

~~~sh
sed -e '1s@//@ @' -e 's/—/ /g' -e 's@ / @ @g' Crumbs.txt | wc -w
~~~

The exact count for unusual Unicode characters depends on the platform’s `wc -w`. FreeBSD and macOS check the remaining UTF-8 bytes individually. On Linux, GNU `wc` reads whole characters in a UTF-8 locale. The Windows build reproduces FreeBSD 15.x’s `C.UTF-8` result, independent of the Windows display language. [FreeBSD implementation](https://github.com/freebsd/freebsd-src/blob/releng/15.0/usr.bin/wc/wc.c) · [Apple implementation](https://github.com/apple-oss-distributions/text_cmds/blob/main/wc/wc.c) · [GNU word counting](https://www.gnu.org/software/coreutils/manual/html_node/wc-invocation.html)

### Build and run from source

Use the development branch for this edition. From a terminal in the folder where you keep source checkouts, run the following as your desktop account.

~~~sh
git clone --branch development https://github.com/AlfredoLlaquet/prettywriterapp.git
cd prettywriterapp
~~~

For a subsequent update, save open manuscripts, close the editor, run `git pull --ff-only` in the same checkout, rebuild, and repeat the original install command with the same prefix.

#### FreeBSD

Install the dependencies as root. The base system supplies the C/C++ compiler and libarchive. The additional font package supplies color emoji.

~~~sh
pkg install git cmake ninja pkgconf glib qt6-base qt6-wayland kf6-syntax-highlighting hunspell en-hunspell en-mythes poppler-utils noto-emoji
~~~

From the checkout as the desktop account, use the CMake build below. Build all targets to include the tests. `ctest` needs the graphical session and dictionaries.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/prettywriter --version
~~~

To install system-wide, run `cmake --install build --prefix /usr/local` as root in the checkout. Launch `prettywriter` as your desktop account. Base make is an alternative. Run `make` and `make check` as the desktop account, then `make install` as root. A personal installation can use `make install PREFIX="$HOME/.local"`; the desktop session needs that prefix’s `bin` directory on its `PATH`.

#### OpenBSD

On OpenBSD 8.0 install the base and X sets. Install the build tools and libraries as root.

~~~sh
pkg_add git cmake-core ninja qt6-qtbase kf6-syntax-highlighting glib2 libarchive hunspell poppler-utils python3
~~~

In the development checkout, build the executable and fetch the pinned dictionaries and their upstream notices as the desktop account.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
  -DQt6_DIR="$(pkg_info -L qt6-qtbase | sed -n 's|/Qt6Config\.cmake$||p')"
cmake --build build
python3 packaging/shared/stage.py --destination "$PWD/build/word-data"
~~~

Install as root from the same directory, then run `prettywriter --smoke-test` inside the desktop session as your usual account.

~~~sh
cmake --install build --prefix /usr/local
install -d /usr/local/share/prettywriter /usr/local/share/doc/prettywriter/third-party
cp -R build/word-data/dictionaries build/word-data/thesaurus /usr/local/share/prettywriter/
cp -R build/word-data/third-party/MyThes build/word-data/third-party/SCOWL /usr/local/share/doc/prettywriter/third-party/
~~~

The OpenBSD port recipe arranges the same installation under `/usr/local` and adds the native package database entries. It uses an OpenBSD ports tree and matching binary dependencies. For the 8.0 release tree, the workflow verifies `ports.tar.gz` against the signed `SHA256.sig` with the OpenBSD 8.0 base key, stages the checksummed source from the checkout into `/usr/ports/distfiles`, and builds under `/usr/ports/mystuff/editors/prettywriter`. The recipe and native installation procedure are versioned with the application. [OpenBSD recipe](https://github.com/AlfredoLlaquet/prettywriterapp/tree/development/packaging/openbsd) · [OpenBSD ports guide](https://www.openbsd.org/faq/ports/ports.html)

#### Linux

Install a C++17 compiler, pkg-config, CMake and Ninja, the Qt 6 development modules, KDE Frameworks 6 Syntax Highlighting development files, GLib, libarchive and Hunspell, plus runtime English spelling and thesaurus data and `pdftotext`. Select the Qt platform plugin for your desktop. Package names vary by distribution. With these available, use the same CMake configure, build, and test commands as on FreeBSD. A per-account installation can use `cmake --install build --prefix "$HOME/.local"`.

The Linux distribution recipe produces a Flatpak using the shared KDE runtime and stages the dictionaries and PDF conversion tool. The checkout contains the manifest and the procedure for testing a Flatpak installation. [Linux build recipe](https://github.com/AlfredoLlaquet/prettywriterapp/tree/development/packaging/flatpak)

#### Windows

The Windows build uses the **MSYS2 UCRT64** environment. Install the UCRT64 versions of GCC, CMake, Ninja, pkgconf, Qt 6 base, KDE syntax-highlighting, GLib, libarchive, Poppler, Hunspell, and Python. In the UCRT64 shell, open the development checkout and run these commands.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
python packaging/shared/stage.py --destination build/test-data
export DICPATH="$(cygpath -m "$PWD/build/test-data/dictionaries")"
export PRETTYWRITER_THESAURUS_DIR="$(cygpath -m "$PWD/build/test-data/thesaurus")"
ctest --test-dir build --output-on-failure
./build/prettywriter.exe
~~~

The release recipe stages the x64 executable, Qt libraries and plugins, spelling and thesaurus data, and PDF helper. The setup script provides per-account installation, a Start menu shortcut, optional desktop and Open With entries, and normal Windows uninstallation. The complete UCRT64 package list and deployment commands are in the [Windows workflow](https://github.com/AlfredoLlaquet/prettywriterapp/blob/development/.github/workflows/windows.yml).

#### macOS

The native macOS recipe uses Xcode command line tools, CMake, Homebrew GLib, Hunspell, libarchive, pkgconf and Ninja, and a native Qt 6 SDK. From the development checkout, the recipe builds the matching KDE highlighting library with that Qt. For a local build using the recipe’s Qt 6.8.3 SDK, set `qt_sdk` to the actual Qt prefix on your Mac, then run the following as your desktop account.

~~~sh
qt_sdk="$HOME/Qt/6.8.3/macos"
python3 packaging/macos/highlighting.py "$qt_sdk" "$PWD/build"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$qt_sdk;$PWD/build/kde" \
  -DLibArchive_INCLUDE_DIR="$(brew --prefix libarchive)/include" \
  -DLibArchive_LIBRARY="$(brew --prefix libarchive)/lib/libarchive.dylib"
cmake --build build
cmake --install build --prefix "$PWD/build/installed"
python3 packaging/shared/stage.py --destination "$PWD/build/installed/Pretty Writer™.app/Contents/Resources"
open "build/installed/Pretty Writer™.app"
~~~

The full release recipe assembles a native app on each architecture, collects the dependency licenses, combines the two builds, and tests the disk image. [macOS build recipe](https://github.com/AlfredoLlaquet/prettywriterapp/tree/development/packaging/macos)

### Verify a download

Open a terminal in the folder where you extracted the package and `SHA256SUMS`. Run the following commands. The first command calculates the checksum of your copy. The second shows the checksum that came with the package. Check that the two values match before installing.

~~~sh
sha256 -q prettywriter-0.7.0-FreeBSD-15-amd64.pkg
cat SHA256SUMS
~~~

Several development builds can share a version number. Use the GitHub Actions run where you downloaded `freebsd15-installer` to find the source commit and the installation reports for that build.

The native build records the source commit in the package manifest. To inspect the locally installed package, run `pkg info prettywriter`. To check the files it installed against the package database, run `pkg check -s prettywriter`. A future release has its own checksums. The release workflow includes preparation of GitHub artifact attestations, which can be verified for a published asset using `gh attestation verify FILE --repo AlfredoLlaquet/prettywriterapp`. [Release workflow](https://github.com/AlfredoLlaquet/prettywriterapp/blob/development/.github/workflows/release.yml) · [GitHub CLI verification](https://cli.github.com/manual/gh_attestation_verify)

### License and warranty

Pretty Writer™ is licensed under the GNU General Public License, version 3 only (GPL-3.0-only). The Pretty Text v2 specification and its examples are licensed under Creative Commons Attribution 4.0 International (CC BY 4.0). The BSD first badge carries its own CC0 dedication. You retain the rights to your writing. [Software license](LICENSE) · [Pretty Text v2 specification](https://github.com/AlfredoLlaquet/prettytext)

**Disclaimer of warranty and liability**

Pretty Writer™ is provided free of charge, as is, without warranty of any kind. The software may contain defects that result in data loss, file corruption, or other damage. Users are responsible for maintaining independent backups of their manuscripts. To the fullest extent permitted by applicable law, the copyright holder accepts no liability for damages arising from the use of Pretty Writer™.

**Pretty Writer™**\
Copyright © 2026 Alfredo Llaquet-Alsina.

The software license does not grant permission to use the Pretty Writer™ name or logo as branding for derivative products. All trademark rights are reserved to the extent permitted by law.

### Licenses and credits

**Help → Licenses** opens the project license, artwork and data notices, and component inventory offline. **Help → About Pretty Writer™ → View License** also opens the project license. The FreeBSD package includes the vendored MyThes reader and Unicode-derived symbol catalog with their notices. The system package manager supplies Qt, KDE highlighting, GLib, Hunspell, the English spelling dictionary and thesaurus data, and the PDF extraction tool. Installed notices are under `/usr/local/share/doc/prettywriter`. The OpenBSD, Flatpak, Windows, and macOS recipes stage the notices for the components they distribute. [Third-party notices](NOTICE.md)
