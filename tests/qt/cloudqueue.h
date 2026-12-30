// Included by test-cloudprovider.cpp inside the isolated Unix fixture.
const char writableDrive[] = R"script(#!/bin/sh
set -eu
PATH=/bin:/usr/bin
remote="$XDG_DATA_HOME/remote"
printf '%s %s %s\n' "$1" "$2" "$3" >> "$XDG_DATA_HOME/requests"
case "$1 $2 $3" in
  "filesystem info /my-files") echo '{"uid":"root"}' ;;
  "filesystem info /my-files/dir")
    echo '{"uid":"dir","parentUid":"root","name":{"ok":true,"value":"My drafts"},"type":"folder"}' ;;
  "filesystem info /my-files/"*)
    n=${3##*/}
    prefix=
    parent=dir
    case "$3" in
      /my-files/leaf/*|/my-files/earlier-*)
        parent=leaf
        prefix=earlier-
        remote="$XDG_DATA_HOME/recovered"
        n=${n#earlier-} ;;
    esac
    [ -f "$remote/$n" ] || exit 1
    printf '{"uid":"%s","parentUid":"%s","name":{"ok":true,"value":"%s"},"type":"file","activeRevision":{"uid":"%s"}}\n' "$prefix$n" "$parent" "$n" "$(cksum < "$remote/$n")" ;;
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
    if [ -e "$XDG_DATA_HOME/slow-read" ]; then sleep 3; fi
    shift 2
    count=0
    for target in "$@"; do [ "$target" = "--json" ] || output="$target"; done
    while [ "$#" -gt 2 ]; do
      cp "$remote/${1##*/}" "$output/"
      count=$((count+1))
      shift
    done
    printf '{"transferredItems":%s,"failedItems":0}\n' "$count" ;;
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
        Provider drive(current(prefs), config);
        bool exists = false;
        CHECK(drive.connectDrive(false, exists) && exists);
        QList<Entry> files;
        CHECK(drive.lookup(members(main, true), files, Provider::Lookup::CheckNames));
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
    const auto requests = folder.filePath("requests");
    writeFile(requests, {});
    writeFile(remote + main, "Other computer");
    writeFile(copy, "Unsynchronized edits");
    writeFile(directory(copy) + "/" + characters, "More changes");
    QString error;
    published(prefs, copy);
    finish(prefs);
    CHECK(contents(remote + main) == "Unsynchronized edits");
    CHECK(contents(remote + characters) == "More changes");
    CHECK(contents(requests).count("filesystem upload ") == 2);
    CHECK(!contents(requests).contains("filesystem list "));
    CHECK(!contents(requests).contains("filesystem download "));
    writeFile(requests, {});
    published(prefs, copy);
    finish(prefs);
    CHECK(contents(requests).isEmpty());
    QImage picture(2, 3, QImage::Format_RGB32);
    picture.fill(Qt::green);
    CHECK(picture.save(folder.filePath("View.png")));
    QStringList text{"● View.png ○"};
    CHECK(preparePictures(folder.filePath(main), copy, text, error));
    CHECK(text.first().startsWith("● pw-image-") && text.first().endsWith(".png ○"));
    const auto source = reference(copy);
    CHECK(source.value("name") == main);
    CHECK(reopen(prefs, nullptr, source) == copy);
    CHECK(contents(requests).isEmpty());
    auto wrong = source;
    wrong["identity"] = "different account";
    CHECK(reopen(prefs, nullptr, wrong).isEmpty());

    const auto originalPath = directory(copy);
    const auto image = QDir(originalPath).entryList({"pw-image-*"}).first();
    const auto expectedImage = contents(originalPath + "/" + image);
    writeFile(copy, QString("Unsynchronized edits\n%1").arg(text.first()).toUtf8());
    const auto expected = contents(copy);
    writeFile(folder.filePath("fail"), "refused");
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
    CHECK(contents(remote + main) == "Unsynchronized edits");
    CHECK(QFile::remove(folder.filePath("fail")));
    bool warned = false;
    QTimer answer;
    QObject::connect(&answer, &QTimer::timeout, [&] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        CHECK(box->text().contains("out of date") && box->informativeText().contains(local));
        CHECK(box->defaultButton() == box->button(QMessageBox::Cancel));
        box->button(warned ? QMessageBox::Open : QMessageBox::Cancel)->click();
        warned = true;
    });
    answer.start(20);
    writeFile(requests, {});
    CHECK(reopen(prefs, nullptr, source).isEmpty() && warned);
    CHECK(contents(requests).isEmpty());
    const auto fresh = reopen(prefs, nullptr, source);
    answer.stop();
    CHECK(!fresh.isEmpty() && contents(fresh) == "Unsynchronized edits");
    CHECK(!contents(requests).contains("filesystem list "));
    CHECK(contents(requests).count("filesystem download ") == 1);
    CHECK(contents(directory(fresh) + "/" + characters) == "More changes");

    // A second instance has only the local settings and a new connection.
    Provider restarted(current(prefs), config);
    QList<Entry> restored;
    writeFile(requests, {});
    CHECK(restarted.connectDrive(false, exists) && exists);
    CHECK(restarted.lookup(members(main, true), restored) && restored.size() == 2);
    CHECK(!contents(requests).contains("filesystem list "));
    CHECK(contents(requests).contains("filesystem info /my-files/dir"));
    CHECK(contents(requests).contains("filesystem info /my-files/Example.pretty.txt"));
    auto other = current(prefs);
    other.identity = "different";
    CHECK(!Provider(other, config).connectDrive(false, exists));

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

    // Cancel a wait without canceling the save. Then wait for the newest
    // of two queued saves in one modal window and check what was opened.
    const auto closing = reopen(prefs, nullptr, source);
    CHECK(!closing.isEmpty());
    writeFile(requests, {});
    writeFile(folder.filePath("delay"), "slow");
    writeFile(closing, "First of two saves");
    published(prefs, closing);
    QProgressDialog *waiting = nullptr;
    bool cancelWait = true, opened = false;
    QTimer observe;
    QObject::connect(&observe, &QTimer::timeout, [&] {
        auto *dialog = qobject_cast<QProgressDialog *>(QApplication::activeModalWidget());
        if (!dialog) return;
        CHECK(dialog->isVisible() && dialog->windowModality() == Qt::ApplicationModal);
        const auto text = dialog->labelText();
        if (text.startsWith("Finishing the upload")) {
            CHECK(text.contains(main) && text.contains("Proton Drive"));
            if (cancelWait) {
                cancelWait = false;
                dialog->findChild<QPushButton *>()->click();
            } else waiting = dialog;
        } else if (text.startsWith("Opening")) {
            CHECK(dialog == waiting && text.contains(main));
            opened = true;
        }
    });
    clock.restart();
    while (!contents(requests).contains("filesystem upload ") && clock.elapsed() < 15000) {
        QApplication::processEvents();
        QThread::msleep(10);
    }
    CHECK(contents(requests).contains("filesystem upload "));
    writeFile(closing, "Saved after a slow upload");
    published(prefs, closing);
    release(prefs, closing);
    observe.start(10);
    CHECK(reopen(prefs, nullptr, source).isEmpty() && !cancelWait);
    CHECK(waitingForUpload(prefs, main));
    CHECK(QFile::remove(folder.filePath("delay")));
    writeFile(folder.filePath("slow-read"), "slow");
    const auto identical = reopen(prefs, nullptr, source);
    observe.stop();
    CHECK(QFile::remove(folder.filePath("slow-read")));
    CHECK(opened && contents(identical) == "Saved after a slow upload");
    CHECK(!QFileInfo::exists(directory(closing)));

    CHECK(!identical.isEmpty());
    auto retired = retire(identical, true, current(prefs));
    CHECK(retired.removed && retired.report.isEmpty() && retired.localFile.isEmpty());
    CHECK(!QFileInfo::exists(directory(identical)));
    forgetCopy(prefs, identical);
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
    // Opening two tabs at startup shares a single window. Restoring a second
    // window with the same references must not make new working folders.
    prefs.settings().setValue("editor/backup", false);
    const auto first = QStringLiteral("One.pretty.txt");
    const auto second = QStringLiteral("Two.pretty.txt");
    writeFile(remote + first, "Opening line");
    writeFile(remote + second, "Another opening line");
    auto firstRef = source, secondRef = source;
    firstRef["name"] = first;
    secondRef["name"] = second;
    const QJsonObject layout{{"tabs", QJsonArray{QJsonObject{{"cloud", firstRef}}, QJsonObject{{"cloud", secondRef}}}}};
    MainWindow originalWindow(prefs), otherWindow(prefs);
    originalWindow.setAttribute(Qt::WA_DeleteOnClose, false);
    otherWindow.setAttribute(Qt::WA_DeleteOnClose, false);
    QStringList openedPaths;
    {
        OpenProgress progress;
        progress.remaining = 2;
        CHECK(originalWindow.restoreWorkspace(layout, &progress).isEmpty());
        CHECK(progress.window && progress.window->labelText().contains(second));
        CHECK(progress.remaining == 0 && originalWindow.tabCount() == 2);
        openedPaths << workingPath(prefs, first) << workingPath(prefs, second);
        writeFile(requests, {});
        CHECK(otherWindow.restoreWorkspace(layout, &progress).isEmpty());
        CHECK(otherWindow.path().isEmpty() && otherWindow.tabCount() == 1);
        CHECK(otherWindow.openDocumentInTab(openedPaths.first()));
        CHECK(originalWindow.path() == openedPaths.first() && otherWindow.path().isEmpty());
        CHECK(contents(requests).isEmpty());
    }
    originalWindow.close();
    otherWindow.close();
    finish(prefs);
    for (const auto &openedPath : openedPaths) CHECK(!QFileInfo::exists(directory(openedPath)));

    // Cancel an actual read. The partial copy must never become an open tab.
    writeFile(folder.filePath("slow-read"), "slow");
    OpenProgress canceled;
    QTimer::singleShot(100, [&] {
        CHECK(canceled.window && canceled.window->labelText().contains(first));
        canceled.window->findChild<QPushButton *>()->click();
    });
    CHECK(reopen(prefs, nullptr, firstRef, {}, &canceled).isEmpty() && canceled.canceled());
    finish(prefs);
    CHECK(workingPath(prefs, first).isEmpty());
    CHECK(QFile::remove(folder.filePath("slow-read")));
    CHECK(!validName("../invalid") && !validName("C:\\bad") && validName("Capítol 風.pretty.txt"));
}
