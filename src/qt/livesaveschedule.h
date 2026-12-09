#pragma once

#include <QtGlobal>

// Times are monotonic milliseconds. Live saving starts a new interval when the
// first edit arrives after a snapshot. Later edits can move only the quiet pause.
class LiveSaveSchedule {
public:
    void edited(qint64 now)
    {
        if (firstEdit_ < 0) firstEdit_ = now;
        lastEdit_ = now;
    }

    void reset() { firstEdit_ = -1; }

    qint64 delayUntilSave(qint64 now, qint64 intervalMs) const
    {
        if (firstEdit_ < 0) return -1;
        const qint64 due = firstEdit_ + intervalMs;
        const qint64 afterPause = qMax(due, lastEdit_ + 300);
        return qMax<qint64>(0, qMin(afterPause, due + 5000) - now);
    }

private:
    qint64 firstEdit_ = -1;
    qint64 lastEdit_ = 0;
};
