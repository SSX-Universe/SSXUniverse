// Copied from SSX 3 (the decomp's src/intersect/nash.h).
#ifndef INTERSECT_NASH_H
#define INTERSECT_NASH_H

#include "common.h"
#include "vector.h"
#include "outside.h"

namespace ssx::online::ssx3::game {

// 2 to the power n, built straight from the float exponent bits (PSP name).
inline float ipow2f(int n)
{
    int bits = (n + 127) << 23;
    return *reinterpret_cast<float*>(&bits);
}

// The collision octree library. Only the declarations used by decompiled code are here.
namespace nash {

// What a node in the octree belongs to. Only the values used by decompiled code are listed.
enum NodeType {
    instance = 0, // PSP name (nash::instance): a world instance
    kNodeType1 = 1, // what terrain patches use
    kNodeType2 = 2, // what rail modifiers use
};

// A node in the octree's lists (PSP layout). Size 0x8.
class Node {
public:
    Node* getnextnode() { return next; } // PSP name

    // PORT: 4-byte links (ps2::ptr32). tInstanceAudio, a record of the world audio files read in place, is a node,
    // so the node keeps its PS2 size; nodes live in the heap, the arena or file data, all in the low 4 GB.
    /* 0x0 */ ps2::ptr32<Node> next;
    /* 0x4 */ ps2::ptr32<Node> prev;
};
static_assert(sizeof(Node) == 0x8, "nash::Node is part of a file record");

// Where a cell lies relative to a query's test (PSP names).
enum ProximityResult {
    inside = 0,
    outside = 1,
    crossing = 2,
};

struct CellKey {
    // How the box meets this key's cell (PSP name): 0 when the box holds the whole cell, 2 when it crosses the
    // cell's edge, 1 when they don't meet.
    int iscrossingbox(const tBoundBox& box) const;

    // Whether the box lies inside this key's cell widened by 0.2 cells on each side (PSP name).
    bool isboxinside(const tBoundBox& box) const
    {
        float size = ipow2f(level);
        return (x - 0.2f) * size <= box.MinPoint.x && (y - 0.2f) * size <= box.MinPoint.y &&
               (z - 0.2f) * size <= box.MinPoint.z && box.MaxPoint.x <= ((x + 1) + 0.2f) * size &&
               box.MaxPoint.y <= ((y + 1) + 0.2f) * size && box.MaxPoint.z <= ((z + 1) + 0.2f) * size;
    }

    // The same cell at the same level (PSP name).
    bool operator==(const CellKey& other) const
    {
        return level == other.level && x == other.x && y == other.y && z == other.z;
    }

    // Whether the other key's cell is this one or lies inside it (PSP name).
    bool ischildorself(const CellKey& other) const
    {
        int shift = level - other.level;
        if (shift < 0) {
            return false;
        }
        if (shift == 0) {
            return other.x == x && other.y == y && other.z == z;
        }
        return (other.x >> shift) == x && (other.y >> shift) == y && (other.z >> shift) == z;
    }

    // The key of the cell one level up that holds this one (PSP name).
    CellKey parent() const
    {
        CellKey key;
        key.level = level + 1;
        key.x = x >> 1;
        key.y = y >> 1;
        key.z = z >> 1;
        return key;
    }

    /* 0x0 */ int level;
    /* 0x4 */ int x;
    /* 0x8 */ int y;
    /* 0xC */ int z;
};

// A singly linked list of nodes (PSP layout). Size 0x4.
class NodeList {
public:
    NodeList() : head(0) {}
    Node* gethead() const { return head; } // PSP name

    bool empty() const
    {
        return head == 0;
    }

    void add(Node* node)
    {
        if (head) {
            head->prev = node;
        }
        node->next = head;
        node->prev = 0;
        head = node;
    }

    void remove(Node* node)
    {
        if (node->next) {
            node->next->prev = node->prev;
        }
        if (node->prev) {
            node->prev->next = node->next;
        } else {
            head = node->next;
        }
    }

    /* 0x0 */ Node* head;
};

// A cell of the octree (PSP layout). Size 0x2C.
class Cell {
public:
    Cell() { MEM_fill(children, 0, sizeof(children)); }
    // A cell at key with one child already in place, the cell at childKey (PSP signature).
    Cell(const CellKey& childKey, Cell* child, const CellKey& key)
    {
        int x = childKey.x - key.x * 2;
        int y = childKey.y - key.y * 2;
        int z = childKey.z - key.z * 2;
        MEM_fill(children, 0, sizeof(children));
        children[x][y][z] = child;
    }

    Node* getinsidehead(NodeType type) const { return nodesinside[type].gethead(); } // PSP name

    void addnode(NodeType type, Node* node, const CellKey& key, const CellKey& cellKey);
    void remnode(NodeType type, Node* node, const CellKey& key, const CellKey& cellKey);
    void movenode(NodeType type, Node* node, const CellKey& oldKey, const CellKey& newKey, const CellKey& cellKey);

    // Calls the callback on this cell and on the cells below it.
    template <class T> void descend(const T& callback) const;
    // Calls the callback on each child cell with the child key (PSP name). Stops at level 11.
    template <class T> void traverse(const T& callback, const CellKey& key) const;
    // Runs the test's query on this cell, whose key is key (PSP name).
    template <class A, class B, class C>
    void query(const A& crossingcallback, const B& insidecallback, const C& test, const CellKey& key) const;

    bool empty()
    {
        if (children[0][0][0] || children[0][0][1] || children[0][1][0] || children[0][1][1]
            || children[1][0][0] || children[1][0][1] || children[1][1][0] || children[1][1][1]) {
            return false;
        }
        for (int i = 0; i < 3; i++) {
            if (!nodesinside[i].empty()) {
                return false;
            }
        }
        return true;
    }

    /* 0x00 */ Cell* children[2][2][2];
    /* 0x20 */ NodeList nodesinside[3];
};

template <class T> inline void Cell::descend(const T& callback) const
{
    callback(*this);
    if (children[0][0][0]) {
        children[0][0][0]->descend(callback);
    }
    if (children[0][0][1]) {
        children[0][0][1]->descend(callback);
    }
    if (children[0][1][0]) {
        children[0][1][0]->descend(callback);
    }
    if (children[0][1][1]) {
        children[0][1][1]->descend(callback);
    }
    if (children[1][0][0]) {
        children[1][0][0]->descend(callback);
    }
    if (children[1][0][1]) {
        children[1][0][1]->descend(callback);
    }
    if (children[1][1][0]) {
        children[1][1][0]->descend(callback);
    }
    if (children[1][1][1]) {
        children[1][1][1]->descend(callback);
    }
}

// The PSP order: the child keys step through the eight octants one coordinate at a time.
template <class T> inline void Cell::traverse(const T& callback, const CellKey& key) const
{
    if (key.level == 11) {
        return;
    }
    CellKey child;
    child.level = key.level - 1;
    child.x = key.x * 2;
    child.y = key.y * 2;
    child.z = key.z * 2;
    if (children[0][0][0]) {
        callback(*children[0][0][0], child);
    }
    child.x++;
    if (children[1][0][0]) {
        callback(*children[1][0][0], child);
    }
    child.y++;
    if (children[1][1][0]) {
        callback(*children[1][1][0], child);
    }
    child.x--;
    if (children[0][1][0]) {
        callback(*children[0][1][0], child);
    }
    child.z++;
    if (children[0][1][1]) {
        callback(*children[0][1][1], child);
    }
    child.x++;
    if (children[1][1][1]) {
        callback(*children[1][1][1], child);
    }
    child.y--;
    if (children[1][0][1]) {
        callback(*children[1][0][1], child);
    }
    child.x--;
    if (children[0][0][1]) {
        callback(*children[0][0][1], child);
    }
}

class Cell;

namespace privy {

// Walks the cells a test selects, calling the callbacks on their nodes (PS2 names from the retail symbols).
// The query templates make one of these on the stack per octant. The first callback gets the cells crossing the
// test.s edge, the second whole subtrees inside it. The out-of-line bodies are in intersect/nashquery.h.
template <class A, class B, class C> class QueryHelper {
public:
    void help(const A& crossingcallback, const B& insidecallback, const C& test, const Cell* cell,
              const CellKey& key);
    void helpX(const A& crossingcallback, const B& insidecallback, const C& test, const Cell* cell,
               const CellKey& key);
};

// The box test: a cell inside the box gets the whole subtree, a cell crossing the box's edge is walked by helpX.
template <class A, class B> class QueryHelper<A, B, tBoundBox> {
public:
    void help(const A& crossingcallback, const B& insidecallback, const tBoundBox& box, const Cell* cell,
              const CellKey& key)
    {
        int crossingbox = key.iscrossingbox(box);
        if (crossingbox == inside) {
            cell->descend(insidecallback);
        } else if (crossingbox == crossing) {
            helpX(crossingcallback, insidecallback, box, cell, key);
        }
    }
    void helpX(const A& crossingcallback, const B& insidecallback, const tBoundBox& box, const Cell* cell,
               const CellKey& key);
};

} // namespace privy

template <class A, class B, class C>
inline void Cell::query(const A& crossingcallback, const B& insidecallback, const C& test,
                        const CellKey& key) const
{
    privy::QueryHelper<A, B, C> helper;
    helper.help(crossingcallback, insidecallback, test, this, key);
}

// One of the eight trees around the origin. Size 0x14.
class Octant {
public:
    Octant() { rootcell = 0; }
    ~Octant() {} // PSP has one; empty on the PS2 (cGame::purge's delete of the cBXNash runs its array loop)
    // Runs the test's query on this tree (PSP name).
    template <class A, class B, class C>
    void query(const A& crossingcallback, const B& insidecallback, const C& test) const
    {
        if (rootcell) {
            rootcell->query(crossingcallback, insidecallback, test, rootkey);
        }
    }

    void addnode(NodeType type, Node* node, const CellKey& key);

    // Calls the callback on the root cell, if the tree has one (PSP name; the callback walks the cells itself).
    template <class T> void traverse(const T& callback) const
    {
        if (rootcell) {
            callback(*rootcell, rootkey);
        }
    }

    // Takes a node out of the tree, freeing the root cell once nothing is left in it.
    void remnode(NodeType type, Node* node, const CellKey& key)
    {
        rootcell->remnode(type, node, key, rootkey);
        if (rootcell->empty()) {
            delete rootcell;
            rootcell = 0;
        }
    }

    // Moves a node between two cells of this tree, rebuilding the path when the tree does not reach the new one
    // (PSP name).
    void movenode(NodeType type, Node* node, const CellKey& oldKey, const CellKey& newKey)
    {
        if (!rootkey.ischildorself(newKey)) {
            remnode(type, node, oldKey);
            addnode(type, node, newKey);
        } else {
            rootcell->movenode(type, node, oldKey, newKey, rootkey);
        }
    }

    /* 0x00 */ CellKey rootkey;
    /* 0x10 */ Cell* rootcell;
};

class Nash {
public:
    Nash() { deletecount = 0; }
    // Runs the test's query with one callback for crossing and inside cells (PSP name).
    template <class T, class C> void intersect(const T& callback, const C& test) const
    {
        query(callback, callback, test);
    }

    // Runs the test's query on all eight trees (PSP name).
    template <class A, class B, class C>
    void query(const A& crossingcallback, const B& insidecallback, const C& test) const
    {
        octant[0][0][0].query(crossingcallback, insidecallback, test);
        octant[0][0][1].query(crossingcallback, insidecallback, test);
        octant[0][1][0].query(crossingcallback, insidecallback, test);
        octant[0][1][1].query(crossingcallback, insidecallback, test);
        octant[1][0][0].query(crossingcallback, insidecallback, test);
        octant[1][0][1].query(crossingcallback, insidecallback, test);
        octant[1][1][0].query(crossingcallback, insidecallback, test);
        octant[1][1][1].query(crossingcallback, insidecallback, test);
    }

    // Calls the callback on all eight trees (PSP name).
    template <class T> void traverse(const T& callback) const
    {
        octant[0][0][0].traverse(callback);
        octant[0][0][1].traverse(callback);
        octant[0][1][0].traverse(callback);
        octant[0][1][1].traverse(callback);
        octant[1][0][0].traverse(callback);
        octant[1][0][1].traverse(callback);
        octant[1][1][0].traverse(callback);
        octant[1][1][1].traverse(callback);
    }

    // Moves a node from the cells its old bounds covered to those of its new bounds.
    void movenode(NodeType type, Node* node, const tBoundBox& newBox, const tBoundBox& oldBox);

    // Finds the cell that holds a box.
    static void findkey(CellKey& key, const tBoundBox& box);

    // Adds a node to the octant on the box's side of the origin.
    void addnode(NodeType type, Node* node, const tBoundBox& box)
    {
        CellKey key;
        findkey(key, box);
        octant[key.x < 0][key.y < 0][key.z < 0].addnode(type, node, key);
    }

    // Removes a node from the octant on the box's side of the origin.
    void remnode(NodeType type, Node* node, const tBoundBox& box)
    {
        deletecount++;
        CellKey key;
        findkey(key, box);
        octant[key.x < 0][key.y < 0][key.z < 0].remnode(type, node, key);
    }

    unsigned int getdeletecount() { return deletecount; } // PSP name

    /* 0x00 */ Octant octant[2][2][2];
    /* 0xA0 */ unsigned int deletecount;
};

}

} // namespace ssx::online::ssx3::game

#endif /* INTERSECT_NASH_H */
