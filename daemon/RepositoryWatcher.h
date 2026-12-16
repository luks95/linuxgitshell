// SPDX-FileCopyrightText: 2026 LinuxGitShell contributors
// SPDX-License-Identifier: MIT

#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

namespace LinuxGitShell
{

// Reports that something a repository's overlay answers depend on may have changed. It watches only
// the paths it is given (never a tree recursively) under a global budget, and says nothing about
// what changed: the owner debounces and refreshes. Paths are never logged.
//
// Replaced files lose their kernel watch, so watched files are re-armed after every event; a path
// that cannot be armed (missing, or the budget or the inotify limit is exhausted) leaves its
// repository degraded, which the owner answers by keeping its polling as the only trigger.
class RepositoryWatcher : public QObject
{
    Q_OBJECT

  public:
    explicit RepositoryWatcher(qsizetype maxWatches, QObject* parent = nullptr);

    RepositoryWatcher(const RepositoryWatcher&) = delete;
    RepositoryWatcher& operator=(const RepositoryWatcher&) = delete;
    RepositoryWatcher(RepositoryWatcher&&) = delete;
    RepositoryWatcher& operator=(RepositoryWatcher&&) = delete;

    // Replaces the set of paths watched on behalf of `root`. Paths shared by several repositories
    // are armed once. Returns whether every path could be armed.
    bool setPaths(const QString& root, const QStringList& paths);
    void remove(const QString& root);

    [[nodiscard]] bool isDegraded(const QString& root) const;
    [[nodiscard]] qsizetype watchCount() const;
    [[nodiscard]] qsizetype maxWatches() const;

  Q_SIGNALS:
    void changed(const QString& root);
    void degradedChanged(const QString& root, bool degraded);

  private:
    void pathChanged(const QString& path);
    void rearm(const QString& path);
    bool arm(const QString& path);
    void releaseUnused();

    qsizetype budget;
    QFileSystemWatcher watcher;
    QHash<QString, QSet<QString>> pathsByRoot;
    QHash<QString, QSet<QString>> rootsByPath;
    QSet<QString> degradedRoots;
};

} // namespace LinuxGitShell
