#include "filehandler.h"

namespace {
QString mediaDirectory(const QString &devicePath)
{
    const int slash = devicePath.lastIndexOf('/');
    return slash >= 0 ? devicePath.left(slash + 1) : devicePath;
}
}

FileHandler::FileHandler(QObject *parent) : QObject(parent)
{
}

FileHandler::~FileHandler() {}

void FileHandler::onPushFileRequest(const QString &serial, const QString &file, const QString &devicePath)
{
    const QString scanDirectory = mediaDirectory(devicePath);
    const QString mkDirPath = scanDirectory.isEmpty() ? QString("/sdcard") : scanDirectory;

    // make sure the target directory exists before pushing (create once, reuse afterwards)
    qsc::AdbProcess* mkDir = new qsc::AdbProcess;
    connect(mkDir, &qsc::AdbProcess::adbProcessResult, this,
            [this, mkDir, serial, file, devicePath, scanDirectory](qsc::AdbProcess::ADB_EXEC_RESULT processResult) {
        switch (processResult) {
        case qsc::AdbProcess::AER_SUCCESS_EXEC:
        case qsc::AdbProcess::AER_ERROR_START:
        case qsc::AdbProcess::AER_ERROR_EXEC:
        case qsc::AdbProcess::AER_ERROR_MISSING_BINARY: {
            mkDir->deleteLater();
            // directory is ready (best effort) -> start the transfer
            qsc::AdbProcess* adb = new qsc::AdbProcess;
            bool isApk = false;
            connect(adb, &qsc::AdbProcess::adbProcessResult, this,
                    [this, adb, isApk, scanDirectory](qsc::AdbProcess::ADB_EXEC_RESULT result) {
                onAdbProcessResult(adb, isApk, scanDirectory, result);
            });
            adb->push(serial, file, devicePath);
            break;
        }
        default:
            break;
        }
    });
    QStringList mkArgs;
    mkArgs << "shell" << "mkdir" << "-p" << mkDirPath;
    mkDir->execute(serial, mkArgs);
}

void FileHandler::onInstallApkRequest(const QString &serial, const QString &apkFile)
{
    qsc::AdbProcess* adb = new qsc::AdbProcess;
    bool isApk = true;
    connect(adb, &qsc::AdbProcess::adbProcessResult, this, [this, adb, isApk](qsc::AdbProcess::ADB_EXEC_RESULT processResult) {
        onAdbProcessResult(adb, isApk, QString(), processResult);
    });

    adb->install(serial, apkFile);
}

void FileHandler::onAdbProcessResult(qsc::AdbProcess *adb, bool isApk, const QString &mediaDirectory, qsc::AdbProcess::ADB_EXEC_RESULT processResult)
{
    switch (processResult) {
    case qsc::AdbProcess::AER_ERROR_START:
    case qsc::AdbProcess::AER_ERROR_EXEC:
    case qsc::AdbProcess::AER_ERROR_MISSING_BINARY:
        emit fileHandlerResult(FAR_ERROR_EXEC, isApk);
        adb->deleteLater();
        break;
    case qsc::AdbProcess::AER_SUCCESS_EXEC:
        emit fileHandlerResult(FAR_SUCCESS_EXEC, isApk);
        if (!isApk && !mediaDirectory.isEmpty()) {
            emit mediaScanRequested(mediaDirectory);
        }
        adb->deleteLater();
        break;
    default:
        break;
    }
}
