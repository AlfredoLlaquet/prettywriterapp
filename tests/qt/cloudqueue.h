// Included by test-cloudprovider.cpp inside the isolated Unix fixture.
const char writableDrive[] = R"script(#!/bin/sh
set -eu
PATH=/bin:/usr/bin
remote="$XDG_DATA_HOME/remote"
case "$1 $2 $3" in
  "filesystem info /my-files") echo '{"uid":"root"}' ;;
  "filesystem list /my-files") echo '[{"uid":"dir","name":{"ok":true,"value":"My drafts"},"type":"folder"}]' ;;
  "filesystem list /my-files/dir")
    sep=
    printf '['
    for f in "$remote"/*; do
      [ -f "$f" ] || continue
      n=${f##*/}
      printf '%s{"uid":"%s","name":{"ok":true,"value":"%s"},"type":"file","activeRevision":{"uid":"%s"}}' "$sep" "$n" "$n" "$(cksum < "$f")"
      sep=,
    done
    echo ']' ;;
  "filesystem copy --name")
    [ "$6" = "/my-files/dir" ] && [ "$7" = "--json" ]
    [ ! -e "$remote/$4" ] || exit 1
    cp "$remote/${5##*/}" "$remote/$4"
    printf '[{"uid":"%s","newUid":"backup","ok":true}]' "${5##*/}" ;;
  "filesystem upload --skip-thumbnails")
    if [ "$4" = "--file-conflict-strategy" ]; then shift 2; fi
    name=${4##*/}
    cp "$4" "$remote/$name"
    if [ -e "$XDG_DATA_HOME/interrupt" ]; then rm "$XDG_DATA_HOME/interrupt"; exit 1; fi
    echo '{"transferredItems":1,"failedItems":0}' ;;
  "filesystem download "*)
    cp "$remote/${3##*/}" "$4/"
    echo '{"transferredItems":1,"failedItems":0}' ;;
  "filesystem trash "*)
    rm "$remote/${3##*/}"
    echo '[{"ok":true}]' ;;
  *) exit 1 ;;
esac
)script";

void checkQueue(const QTemporaryDir &folder)
{
    using namespace Cloud;
    const auto remote = folder.filePath("remote/");
    CHECK(QDir().mkpath(remote));
    writeFile(folder.filePath("prettywriter/tools/proton-drive"), writableDrive, true);
    const QString main = "Example.pretty.txt", characters = "Example.pretty.characters.txt";
    const QString dictionary = "Example.pretty.dictionary.txt";
    writeFile(remote + main, "Previous");
    writeFile(remote + dictionary, "Obsolete");
    writeFile(remote + characters, "Previous characters");
    auto contents = [](const QString &file) {
        QFile input(file);
        CHECK(input.open(QIODevice::ReadOnly));
        return input.readAll();
    };
    QString copy;
    const QString config = folder.filePath("resume.ini");
    {
        Preferences prefs(config);
        prefs.settings().setValue("cloud/provider", "Proton Drive");
        prefs.settings().setValue("cloud/folder", "My drafts");
        prefs.settings().setValue("cloud/identity", "root");
        Provider drive(current(prefs));
        bool exists = false;
        CHECK(drive.connectDrive(false, exists) && exists);
        QList<Entry> files;
        CHECK(drive.list(files));
        copy = makeWorkingCopy(prefs, main, files, true);
        CHECK(!copy.isEmpty());
        writeFile(copy, "Replacement");
        writeFile(directory(copy) + "/" + characters, "New characters");
        // Finish a request remotely and lose the reply. Restart with the same
        // working folder. The completed member must be recognized on retry.
        writeFile(folder.filePath("interrupt"), "1");
        QString error;
        CHECK(!sendCopy(drive, copy, error));
        CHECK(contents(remote + characters) == "New characters");
        CHECK(contents(remote + main) == "Previous");
        published(prefs, copy);
        CHECK(QFile::exists(directory(copy) + "/.pw-pending"));
        prefs.settings().setValue("cloud/connected", true);
    }
    Preferences prefs(config);
    Cloud::start(prefs);
    QElapsedTimer clock;
    clock.start();
    while (QFile::exists(directory(copy) + "/.pw-pending") && clock.elapsed() < 45000) {
        QApplication::processEvents();
        QThread::msleep(10);
    }
    CHECK(!QFile::exists(directory(copy) + "/.pw-pending"));
    CHECK(contents(remote + main) == "Replacement");
    CHECK(!QFile::exists(remote + dictionary));
    CHECK(contents(remote + characters) == "New characters");
    CHECK(workingPath(prefs, main) == copy);
    Provider drive(current(prefs));
    bool exists = false;
    CHECK(drive.connectDrive(false, exists) && exists);
    const auto original = copy + ".20261224-123456-abcd1234.bak";
    const auto saved = remote + QFileInfo(original).fileName();
    CHECK(QFile::copy(copy, original));
    prefs.settings().setValue("editor/backup", false);
    backUpOnDrive(prefs, copy, original);
    finish(prefs);
    CHECK(!QFileInfo::exists(saved));
    prefs.settings().setValue("editor/backup", true);
    backUpOnDrive(prefs, copy, original);
    clock.restart();
    while (!QFileInfo::exists(saved) && clock.elapsed() < 45000) {
        QApplication::processEvents();
        QThread::msleep(10);
    }
    finish(prefs);
    CHECK(contents(saved) == "Replacement" && contents(original) == "Replacement");
    CHECK(QDir(directory(copy) + "/.pw-backups").entryList(QDir::Files).isEmpty());
    writeFile(remote + main, "Other computer");
    writeFile(copy, "Unsynchronized edits");
    writeFile(directory(copy) + "/" + characters, "More changes");
    QString error;
    CHECK(!sendCopy(drive, copy, error) && !error.isEmpty());
    CHECK(contents(remote + main) == "Other computer");
    CHECK(contents(remote + characters) == "New characters");
    CHECK(contents(copy) == "Unsynchronized edits");
    QImage picture(2, 3, QImage::Format_RGB32);
    picture.fill(Qt::green);
    CHECK(picture.save(folder.filePath("View.png")));
    QStringList text{"● View.png ○"};
    CHECK(preparePictures(folder.filePath(main), copy, text, error));
    CHECK(text.first().startsWith("● pw-image-") && text.first().endsWith(".png ○"));
    CHECK(!validName("../invalid") && !validName("C:\\bad") && validName("Capítol 風.pretty.txt"));
}
