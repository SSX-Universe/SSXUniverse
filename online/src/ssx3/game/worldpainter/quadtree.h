// Copied from SSX 3 (the decomp's src/worldpainter/quadtree.h).
#ifndef WORLDPAINTER_QUADTREE_H
#define WORLDPAINTER_QUADTREE_H

#include "common.h"

namespace ssx::online::ssx3::game {

// A leaf of the quad tree. Size 0x8.
struct tQuadTreeLeafNode {
    unsigned int getKey() const { return m_key; }
    bool operator==(const tQuadTreeLeafNode& other) const
    {
        return m_key == other.m_key && m_data == other.m_data;
    }

    /* 0x0 */ ps2::ptr32<void> m_data; // PORT: ptr32 (the tree is read in place from the world painter file)
    /* 0x4 */ unsigned int m_key;
};
static_assert(sizeof(tQuadTreeLeafNode) == 0x8, "a world painter file record");

// A branch node: the four children, each a node index shifted up by one (bit 0 is the flags' sub-node bit).
struct tQuadTreeSubNode {
    unsigned short getSubNode(unsigned short x, unsigned short y) const { return m_children[(x << 1) | y] >> 1; }
    unsigned short getSubNode(int index) const { return m_children[index] >> 1; } // PSP name

    /* 0x0 */ unsigned short m_children[4];
};

struct tQuadTreeNodeFlags {
    bool isSubNode() const { return m_flags[0] & 1; }

    /* 0x0 */ unsigned short m_flags[4];
};

// One node of the tree: a branch or a leaf. Size 0x8.
union tQuadTreeNode {
    bool isSubNode() const { return m_flags.isSubNode(); }
    unsigned short getSubNode(unsigned short x, unsigned short y) const { return m_subNode.getSubNode(x, y); }
    unsigned short getSubNode(int index) const { return m_subNode.getSubNode(index); } // PSP name
    // Makes this a leaf (unnamed; see docs/unnamed_symbols.md).
    void setLeafNode(unsigned int key, void* data);
    // Makes this a branch over four nodes (unnamed).
    void setSubNodes(unsigned short child0, unsigned short child1, unsigned short child2, unsigned short child3);
    void init(); // clears the leaf (unnamed)
    const tQuadTreeLeafNode* getLeaf() const
    {
        const tQuadTreeLeafNode* leaf = 0;
        if (!isSubNode()) {
            leaf = &m_leaf;
        }
        return leaf;
    }

    tQuadTreeNodeFlags m_flags;
    tQuadTreeSubNode m_subNode;
    tQuadTreeLeafNode m_leaf;
};

// A quad tree loaded from a world painter file; its nodes follow the header. Layout from the PSP debug info.
// Size 0x28.
class cQuadTree {
public:
    // A tree whose only node is a leaf holding key and data, covering size units from (x, y).
    cQuadTree(unsigned int key, void* data, float x, float y, float size);
    // Puts four nodes back on the free list (unnamed).
    void setFreeNodes(unsigned short node0, unsigned short node1, unsigned short node2, unsigned short node3);
    // Sets the leaf covering the size-wide square at (x, y) (unnamed).
    void setData(float x, float y, float size, unsigned int key, void* data);
    // The recursive part of setData: bitsX and bitsY pick the child at each level (unnamed).
    void setData(tQuadTreeNode* node, unsigned short bitsX, unsigned short bitsY, int width,
                       unsigned int key, void* data);
    // Points the node pointers at the data after the header.
    void resolve();
    // Takes a node off the free list, adding 1024 nodes when it is empty, and returns its index.
    unsigned short getFreeNode();
    const tQuadTreeLeafNode* getLeaf(float x, float y) const;
    // Writes a self-contained copy of the tree for a file: a new buffer holding the header and the used nodes in
    // depth-first order (children renumbered), every field passed through the converters (byte swaps, context
    // passed on). *size gets the buffer's size. PSP name; the PSP build declares it without its body.
    void exportTree(char** data, int* size, void* context, float (*convertFloat)(float, void*),
                    unsigned int (*convert32)(unsigned int, void*),
                    unsigned short (*convert16)(unsigned short, void*)) const;
    // Copies node and its subtree to out from index count on, recording each node's new index in remap (PSP
    // name).
    void exportNode(tQuadTreeNode* out, int& count, int* remap, const tQuadTreeNode* node) const;
    unsigned short getNodeId(const tQuadTreeNode* node) const { return node - m_nodes; } // PSP name
    int convertX(float x) const { return static_cast<int>((x - m_offsetX) * m_scale); }
    int convertY(float y) const { return static_cast<int>((y - m_offsetY) * m_scale); }

    /* 0x00 */ float m_scale;
    /* 0x04 */ float m_offsetX;
    /* 0x08 */ float m_offsetY;
    /* 0x0C */ int m_numUsedNodes;
    /* 0x10 */ int m_numNodes;
    /* 0x14 */ unsigned short m_root;
    /* 0x16 */ unsigned short m_pad;
    /* 0x18 */ tQuadTreeLeafNode m_defaultNode; // returned for positions outside the tree
    // PORT: ptr32s, so that the tree keeps its file layout.
    /* 0x20 */ ps2::ptr32<tQuadTreeNode> m_nodes;
    /* 0x24 */ ps2::ptr32<tQuadTreeNode> m_freeNodes;
};
static_assert(sizeof(cQuadTree) == 0x28, "a world painter file record");

} // namespace ssx::online::ssx3::game

#endif /* WORLDPAINTER_QUADTREE_H */
