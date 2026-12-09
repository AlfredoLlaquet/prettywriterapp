#pragma once

#include <QObject>
#include <QPointer>

class QDialog;
class QWidget;
class DocumentStore;
class ManuscriptEditor;

// One controller travels with each manuscript, including an unnamed draft.
class ManuscriptOptions final : public QObject {
public:
    ManuscriptOptions(ManuscriptEditor *editor, DocumentStore *store, QObject *parent);
    void closeComparison();
    void setLineStyle(int style);
    void showBackupComparison();

private:
    ManuscriptEditor *editor_;
    DocumentStore *store_;
    QPointer<QDialog> comparison_;
};
