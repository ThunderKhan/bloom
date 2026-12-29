#pragma once
#include "document.h"

namespace edits {
// Supply sealed, effective cues from the session's event reader and suggestion
// planner. The callback is never consulted if a persisted list exists.
struct Events {
    vector<Scene> scenes;
    vector<Focus> focus;
};

class Editor {
    using Snapshot = std::shared_ptr<const Draft>;
    Project project;
    std::optional<string> original;
    vector<Snapshot> history;
    Id at = 1, revision = 1;
    bool dirty = false;

    void move(Id op) {
        auto next = edit_cursor(op, revision, revision, at, history.size());
        require(next != 0, Fault::InvalidState);
        at = next;
        dirty = true;
    }
public:
    Editor(Project p, std::optional<string> bytes, auto sealedEvents)
        : project(std::move(p)), original(std::move(bytes)) {
        Draft d{};
        if (original) {
            auto doc = decode(project, *original);
            revision = doc.revision;
            d = std::move(doc.draft);
        } else {
            auto events = sealedEvents();
            d.trimOut = project.sealedUs;
            d.scenes = std::move(events.scenes);
            d.focus = std::move(events.focus);
            for (Id id : project.audio) d.gains.push_back({id});
            validate(project, d);
        }
        history.push_back(std::make_shared<const Draft>(std::move(d)));
    }
    Snapshot current() const { return history.at(at - 1); }
    bool isDirty() const { return dirty; }
    Id base() const { return revision; }

    void change(Id baseRevision, const Draft& candidate) {
        auto next = edit_cursor(1, baseRevision, revision, at, history.size());
        require(next != 0, Fault::Stale);
        validate(project, candidate);
        auto copy = std::make_shared<const Draft>(candidate);
        if (next > history.size()) history.push_back(copy);
        else {
            history.resize(next);
            history.back() = copy;
        }
        at = next;
        dirty = true;
    }
    void undo() { move(2); }
    void redo() { move(3); }
    void save(auto& storage) {
        require(dirty, Fault::InvalidState);
        auto disk = storage.read();
        require(disk == original, Fault::Stale);
        auto next = edit_publish(revision, disk ? decode(project, *disk).revision : 1);
        require(next != 0);
        auto bytes = encode({1, next, project.id, *current()});
        storage.publish(original, bytes, [&](const string& staged) {
            require(staged == bytes && decode(project, staged).revision == next);
        });
        original = std::move(bytes);
        revision = next;
        dirty = false;
    }
};
}
