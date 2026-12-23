import QtQuick

// Only sidebar preferences live here. Session identity and workspace permissions
// always come from the controller, never from a display name or a saved path.
QtObject {
    id: history
    required property var sessions
    property var pinned: []
    property var favorites: []
    property var hidden: []
    property var folded: []
    property var unread: []
    property var aliases: ({})
    property var expanded: []
    property bool showHidden: false
    readonly property int previewCount: 5
    signal save(string state)

    function restore(state) {
        if (!state) return
        let data
        try { data = JSON.parse(state) } catch (error) { return }
        if (!data || typeof data !== "object") return
        pinned = Array.isArray(data.pinned) ? data.pinned : []
        favorites = Array.isArray(data.favorites) ? data.favorites : []
        hidden = Array.isArray(data.hidden) ? data.hidden : []
        folded = Array.isArray(data.folded) ? data.folded : []
        unread = Array.isArray(data.unread) ? data.unread : []
        if (data.aliases && typeof data.aliases === "object") aliases = data.aliases
        prune()
    }
    function persist() {
        save(JSON.stringify({ pinned, favorites, hidden, folded, unread, aliases }))
    }
    function toggle(items, key) {
        return items.includes(key) ? items.filter(item => item !== key) : [key].concat(items)
    }
    function rename(path, name) {
        const next = Object.assign({}, aliases)
        if (name.trim()) next[path] = name.trim()
        else delete next[path]
        aliases = next
        persist()
    }
    function markRead(id) {
        if (!unread.includes(id)) return
        unread = unread.filter(item => item !== id)
        persist()
    }
    function prune() {
        const projects = catalog.projects
        const chats = catalog.byId
        const remaining = Object.keys(aliases).filter(path => projects.has(path))
        if (pinned.every(id => chats.has(id)) && unread.every(id => chats.has(id)) &&
            favorites.concat(hidden, folded).every(path => projects.has(path)) &&
            remaining.length === Object.keys(aliases).length) return
        pinned = pinned.filter(id => chats.has(id))
        unread = unread.filter(id => chats.has(id))
        favorites = favorites.filter(path => projects.has(path))
        hidden = hidden.filter(path => projects.has(path))
        folded = folded.filter(path => projects.has(path))
        const next = {}
        for (const path of remaining) next[path] = aliases[path]
        aliases = next
        persist()
    }
    onSessionsChanged: Qt.callLater(prune)

    readonly property var catalog: {
        const projects = new Map()
        const names = new Map()
        const byId = new Map()
        const chats = []
        const pins = new Set(pinned)
        for (const chat of sessions) {
            if (!chat.workspace && !chat.messageCount && !chat.pending) continue
            byId.set(chat.id, chat)
            if (!chat.workspace) {
                if (!pins.has(chat.id)) chats.push(chat)
                continue
            }
            let group = projects.get(chat.workspace)
            if (!group) {
                const name = aliases[chat.workspace] || chat.folder
                group = { kind: "project", path: chat.workspace, url: chat.workspaceUrl,
                          name, folder: chat.folder, chats: [] }
                const other = names.get(name)
                if (other) {
                    group.name = chat.workspace
                    other.name = other.path
                }
                names.set(name, group)
                projects.set(chat.workspace, group)
            }
            if (!pins.has(chat.id)) group.chats.push(chat)
        }
        return { projects, chats, byId }
    }
    readonly property var projectList: {
        const paths = favorites.concat(Array.from(catalog.projects.keys()).filter(path => !favorites.includes(path)))
        return paths.map(path => catalog.projects.get(path)).filter(Boolean)
    }
    readonly property var rows: {
        const result = []
        const pins = pinned.map(id => catalog.byId.get(id)).filter(Boolean)
        if (pins.length) {
            result.push({ kind: "pinned" })
            for (const chat of pins) result.push(chat)
        }
        result.push({ kind: "projects" })
        let count = 0
        for (const group of projectList) {
            const path = group.path
            if (hidden.includes(path) && !showHidden) continue
            result.push(group)
            ++count
            if (folded.includes(path)) continue
            const all = expanded.includes(path)
            if (!group.chats.length) result.push({ kind: "new", url: group.url })
            for (const chat of all ? group.chats : group.chats.slice(0, previewCount)) result.push(chat)
            if (group.chats.length > previewCount) result.push({ kind: "more", path, all })
        }
        if (!count) result.push({ kind: "open" })
        if (catalog.chats.length) result.push({ kind: "recent" })
        return result.concat(catalog.chats)
    }
    function reveal(id) {
        const chat = catalog.byId.get(id)
        if (!chat || !chat.workspace || pinned.includes(id)) return
        const path = chat.workspace
        if (hidden.includes(path)) showHidden = true
        if (folded.includes(path)) {
            folded = toggle(folded, path)
            persist()
        }
        const group = catalog.projects.get(path)
        if (!expanded.includes(path) && group.chats.findIndex(item => item.id === id) >= previewCount)
            expanded = expanded.concat(path)
    }
}
