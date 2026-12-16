// SPDX-FileCopyrightText: 2026 LinuxGitShell contributors
// SPDX-License-Identifier: MIT

#include "RepositoryWatcher.h"

#include <QFileInfo>

#include <algorithm>

namespace LinuxGitShell
{

RepositoryWatcher::RepositoryWatcher(qsizetype maxWatches, QObject* parent)
    : QObject(parent), budget(std::max<qsizetype>(0, maxWatches))
{
    connect(&watcher, &QFileSystemWatcher::directoryChanged, this, &RepositoryWatcher::pathChanged);
    connect(&watcher, &QFileSystemWatcher::fileChanged, this, &RepositoryWatcher::pathChanged);
}

bool RepositoryWatcher::setPaths(const QString& root, const QStringList& paths)
{
    QStringList ordered;
    QSet<QString> wanted;
    for (const QString& path : paths)
    {
        if (!wanted.contains(path))
        {
            wanted.insert(path);
            ordered.append(path);
        }
    }
    const QSet<QString> previous = pathsByRoot.value(root);

    for (const QString& path : previous)
    {
        if (!wanted.contains(path))
        {
            if (auto it = rootsByPath.find(path); it != rootsByPath.end())
            {
                it->remove(root);
                if (it->isEmpty())
                {
                    rootsByPath.erase(it);
                }
            }
        }
    }

    bool complete = true;
    QSet<QString> kept;
    const QStringList armedList = watcher.files() + watcher.directories();
    const QSet<QString> armed(armedList.cbegin(), armedList.cend());
    for (const QString& path : std::as_const(ordered))
    {
        if (!armed.contains(path) && !arm(path))
        {
            complete = false;
            continue;
        }
        rootsByPath[path].insert(root);
        kept.insert(path);
    }
    if (kept.isEmpty())
    {
        pathsByRoot.remove(root);
    }
    else
    {
        pathsByRoot.insert(root, kept);
    }
    releaseUnused();

    const bool wasDegraded = degradedRoots.contains(root);
    if (complete == wasDegraded)
    {
        if (complete)
        {
            degradedRoots.remove(root);
        }
        else
        {
            degradedRoots.insert(root);
        }
        Q_EMIT degradedChanged(root, !complete);
    }
    return complete;
}

void RepositoryWatcher::remove(const QString& root)
{
    (void)setPaths(root, {});
    degradedRoots.remove(root);
}

bool RepositoryWatcher::isDegraded(const QString& root) const
{
    return degradedRoots.contains(root);
}

qsizetype RepositoryWatcher::watchCount() const
{
    return watcher.files().size() + watcher.directories().size();
}

qsizetype RepositoryWatcher::maxWatches() const { return budget; }

bool RepositoryWatcher::arm(const QString& path)
{
    if (watchCount() >= budget)
    {
        return false;
    }
    return watcher.addPath(path);
}

void RepositoryWatcher::releaseUnused()
{
    QStringList unused;
    const QStringList armed = watcher.files() + watcher.directories();
    for (const QString& path : armed)
    {
        if (!rootsByPath.contains(path))
        {
            unused.append(path);
        }
    }
    if (!unused.isEmpty())
    {
        watcher.removePaths(unused);
    }
}

void RepositoryWatcher::pathChanged(const QString& path)
{
    const QSet<QString> roots = rootsByPath.value(path);
    if (roots.isEmpty())
    {
        return;
    }
    rearm(path);
    for (const QString& root : roots)
    {
        Q_EMIT changed(root);
    }
}

void RepositoryWatcher::rearm(const QString& path)
{
    // A deleted or replaced path drops out of the watcher; arm it again when it exists.
    const QStringList armed = watcher.files() + watcher.directories();
    if (armed.contains(path))
    {
        return;
    }
    if (QFileInfo::exists(path) && watcher.addPath(path))
    {
        return;
    }
    const QSet<QString> roots = rootsByPath.value(path);
    for (const QString& root : roots)
    {
        if (!degradedRoots.contains(root))
        {
            degradedRoots.insert(root);
            Q_EMIT degradedChanged(root, true);
        }
    }
}

} // namespace LinuxGitShell
