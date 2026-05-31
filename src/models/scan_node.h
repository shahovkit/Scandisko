#pragma once

#include <QString>
#include <QVector>
#include <QJsonObject>
#include <QJsonArray>
#include <QStringList>
#include "app_types.h"

struct ScanNode {
    QString name;
    QString path;
    ScanNodeKind kind = ScanNodeKind::File;
    qint64 size = 0;
    bool accessible = true;
    QVector<ScanNode*> children;
    QStringList inaccessibleDirs;

    ScanNode() = default;
    ScanNode(const QString& name, const QString& path, ScanNodeKind kind,
             qint64 size, bool accessible = true)
        : name(name), path(path), kind(kind), size(size), accessible(accessible) {}

    ~ScanNode() {
        qDeleteAll(children);
    }

    // No copy — ownership semantics
    ScanNode(const ScanNode&) = delete;
    ScanNode& operator=(const ScanNode&) = delete;

    QJsonObject toJson() const {
        QJsonObject obj;
        obj["name"] = name;
        obj["path"] = path;
        obj["kind"] = static_cast<int>(kind);
        obj["size"] = size;
        obj["accessible"] = accessible;
        if (!children.isEmpty()) {
            QJsonArray arr;
            for (const auto* child : children)
                arr.append(child->toJson());
            obj["children"] = arr;
        }
        if (!inaccessibleDirs.isEmpty()) {
            QJsonArray arr;
            for (const auto& dir : inaccessibleDirs)
                arr.append(dir);
            obj["inaccessibleDirs"] = arr;
        }
        return obj;
    }

    static ScanNode* fromJson(const QJsonObject& obj) {
        auto* node = new ScanNode();
        node->name = obj["name"].toString();
        node->path = obj["path"].toString();
        node->kind = static_cast<ScanNodeKind>(obj["kind"].toInt());
        node->size = static_cast<qint64>(obj["size"].toDouble());
        node->accessible = obj["accessible"].toBool(true);
        if (obj.contains("children")) {
            const auto arr = obj["children"].toArray();
            for (const auto& val : arr)
                node->children.append(fromJson(val.toObject()));
        }
        if (obj.contains("inaccessibleDirs")) {
            const auto arr = obj["inaccessibleDirs"].toArray();
            for (const auto& val : arr)
                node->inaccessibleDirs.append(val.toString());
        }
        return node;
    }
};
