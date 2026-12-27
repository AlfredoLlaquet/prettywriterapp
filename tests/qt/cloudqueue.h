// Included by test-cloudprovider.cpp inside the isolated Unix fixture.
const char writableDrive[] = R"script(#!/bin/sh
set -eu
PATH=/bin:/usr/bin
remote="$XDG_DATA_HOME/remote"
case "$1 $2 $3" in
  "filesystem info /my-files") echo '{"uid":"root"}' ;;
  "filesystem list /my-files") echo '[{"uid":"dir","name":{"ok":true,"value":"My drafts"},"type":"folder"}]' ;;
  "filesystem create-folder /my-files/dir")
    [ "$4" = "Recovered by Pretty Writer" ] || exit 1
    mkdir "$XDG_DATA_HOME/recovered"
    echo '{"uid":"archive"}' ;;
  "filesystem create-folder /my-files/archive")
    printf '%s' "$4" > "$XDG_DATA_HOME/label"
    echo '{"uid":"leaf"}' ;;
  "filesystem list /my-files/archive")
    echo '[]' ;;
  "filesystem list /my-files/dir"|"filesystem list /my-files/leaf")
    prefix=
    if [ "$3" = "/my-files/leaf" ]; then
        remote="$XDG_DATA_HOME/recovered"
        prefix="earlier-"
    fi
    sep=
    printf '['
    for f in "$remote"/*; do
      [ -f "$f" ] || continue
      n=${f##*/}
      printf '%s{"uid":"%s","name":{"ok":true,"value":"%s"},"type":"file","activeRevision":{"uid":"%s"}}' "$sep" "$prefix$n" "$n" "$(cksum < "$f")"
      sep=,
    done
    echo ']' ;;
  "filesystem copy --name")
    [ "$6" = "/my-files/dir" ] && [ "$7" = "--json" ]
    [ ! -e "$remote/$4" ] || exit 1
    cp "$remote/${5##*/}" "$remote/$4"
    printf '[{"uid":"%s","newUid":"backup","ok":true}]' "${5##*/}" ;;
  "filesystem upload --skip-thumbnails")
    if [ -e "$XDG_DATA_HOME/delay" ]; then sleep 6; fi
    if [ -e "$XDG_DATA_HOME/fail" ]; then exit 1; fi
    if [ "$4" = "--file-conflict-strategy" ]; then shift 2; fi
    name=${4##*/}
    if [ "$5" = "/my-files/leaf" ]; then remote="$XDG_DATA_HOME/recovered"; fi
    if [ -e "$XDG_DATA_HOME/skipped" ]; then echo '{"skippedItems":1,"failedItems":0}'; exit 0; fi
    cp "$4" "$remote/$name"
    if [ -e "$XDG_DATA_HOME/interrupt" ]; then rm "$XDG_DATA_HOME/interrupt"; exit 1; fi
    echo '{"transferredItems":1,"failedItems":0}' ;;
  "filesystem download /my-files/earlier-"*)
    cp "$XDG_DATA_HOME/recovered/${3##*earlier-}" "$4/"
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
    // A restart never sends an old folder to the original destination.
    finish(prefs);
    CHECK(contents(remote + main) == "Previous");
    CHECK(QFile::exists(directory(copy) + "/.pw-pending"));
    // An explicit save in a live session can reconcile a lost reply.
    published(prefs, copy);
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
    const auto source = reference(copy);
    CHECK(source.value("name") == main);
    const auto fresh = reopen(prefs, nullptr, source);
    CHECK(!fresh.isEmpty() && fresh != copy);
    CHECK(contents(fresh) == "Other computer" && contents(copy) == "Unsynchronized edits");
    auto wrong = source;
    wrong["identity"] = "different account";
    CHECK(reopen(prefs, nullptr, wrong).isEmpty());

    const auto originalPath = directory(copy);
    const auto image = QDir(originalPath).entryList({"pw-image-*"}).first();
    const auto expectedImage = contents(originalPath + "/" + image);
    writeFile(copy, QString("Unsynchronized edits\n%1").arg(text.first()).toUtf8());
    const auto expected = contents(copy);
    published(prefs, copy);
    release(prefs, copy);
    finish(prefs);
    CHECK(!QFileInfo::exists(originalPath));
    const auto reports = prefs.settings().value("cloud/reports").toStringList();
    CHECK(!reports.isEmpty());
    const auto local = reports.last().section('\n', -1);
    CHECK(local.startsWith(folder.path() + "/") && local.endsWith("/" + main));
    CHECK(contents(local) == expected && contents(directory(local) + "/" + image) == expectedImage);
    CHECK(contents(directory(local) + "/" + characters) == "More changes");
    CHECK(QDir(directory(local)).entryList({"*.bak", ".pw-*"}, QDir::Hidden | QDir::Files).isEmpty());
    CHECK(contents(remote + main) == "Other computer");

    // A different revision with the same original bytes is safe to update.
    auto metadata = readRecord(fresh);
    auto versions = metadata["versions"].toObject();
    versions[main] = "changed metadata";
    metadata["versions"] = versions;
    CHECK(writeRecord(fresh, metadata));
    writeFile(fresh, "Saved after a slow upload");
    writeFile(folder.filePath("delay"), "slow");
    bool seen = false;
    QTimer observeProgress;
    QObject::connect(&observeProgress, &QTimer::timeout, [&] {
        for (auto *window : QApplication::topLevelWidgets()) {
            if (window->objectName() != "finishingCloudTransfers" || !window->isVisible()) continue;
            CHECK(window->findChildren<QAbstractButton *>().isEmpty());
            QString labels;
            for (auto *label : window->findChildren<QLabel *>()) labels += label->text();
            if (labels.contains("Proton Drive") && labels.contains(main)) seen = true;
        }
    });
    observeProgress.start(100);
    clock.restart();
    published(prefs, fresh);
    release(prefs, fresh);
    finish(prefs);
    observeProgress.stop();
    CHECK(seen && clock.elapsed() >= 5500);
    CHECK(contents(remote + main) == "Saved after a slow upload");
    CHECK(!QFileInfo::exists(directory(fresh)));
    CHECK(QFile::remove(folder.filePath("delay")));

    const auto identical = reopen(prefs, nullptr, source);
    CHECK(!identical.isEmpty());
    auto retired = retire(identical, true, current(prefs));
    CHECK(retired.removed && retired.report.isEmpty() && retired.localFile.isEmpty());
    CHECK(!QFileInfo::exists(directory(identical)));
    // Previous installations used persistent folders with random names.
    const auto oldFolder = legacyRoot() + "66666666-7890-4422-abcd-000000000001";
    CHECK(QDir().mkpath(oldFolder));
    const auto earlier = oldFolder + "/" + main;
    auto oldRecord = metadata;
    oldRecord.remove("temporary");
    CHECK(writeRecord(earlier, oldRecord));
    writeFile(earlier, "An older unpublished chapter");
    writeFile(oldFolder + "/" + characters, "Earlier characters");
    writeFile(oldFolder + "/" + image, expectedImage);
    writeFile(earlier + ".20261224-123456-abcd1234.bak", "A different draft");
    writeFile(oldFolder + "/.pw-pending", "old ticket");
    CHECK(previousCopies().contains(earlier));
    prefs.settings().setValue("cloud/copies/stale", earlier);
    retirePrevious(prefs, {earlier});
    finish(prefs);
    CHECK(!prefs.settings().contains("cloud/copies/stale"));
    CHECK(!QFileInfo::exists(oldFolder));
    CHECK(contents(remote + main) == "Saved after a slow upload");
    const auto recovery = folder.filePath("recovered/");
    CHECK(contents(recovery + main) == "An older unpublished chapter");
    CHECK(contents(recovery + image) == expectedImage);
    CHECK(contents(recovery + characters) == "Earlier characters");
    CHECK(contents(recovery + main + ".20261224-123456-abcd1234.bak") == "A different draft");
    CHECK(prefs.settings().value("cloud/reports").toStringList().last().contains("Recovered by Pretty Writer"));
    const auto unsafe = reopen(prefs, nullptr, source);
    CHECK(!unsafe.isEmpty());
    CHECK(QFile::link(remote + main, directory(unsafe) + "/unsafe"));
    CHECK(!retire(unsafe, true, current(prefs)).removed);
    CHECK(QFileInfo::exists(unsafe) && QFile::remove(directory(unsafe) + "/unsafe"));
    writeFile(unsafe, "Failed upload");
    writeFile(folder.filePath("skipped"), "yes");
    CHECK(!sendCopy(drive, unsafe, error));
    CHECK(QFile::remove(folder.filePath("skipped")));
    writeFile(folder.filePath("fail"), "refused");
    published(prefs, unsafe);
    release(prefs, unsafe);
    finish(prefs);
    const auto fallback = prefs.settings().value("cloud/reports").toStringList().last().section('\n', -1);
    CHECK(fallback != local && contents(fallback) == "Failed upload");
    CHECK(contents(remote + main) == "Saved after a slow upload");
    CHECK(QFile::remove(folder.filePath("fail")));
    CHECK(!validName("../invalid") && !validName("C:\\bad") && validName("Capítol 風.pretty.txt"));
}
