// Copied from SSX 3 (the decomp's src/worldpainter/quadtree.cpp).
#include "common.h"
#include <string.h>
#include "outside.h"
#include "worldpainter/quadtree.h"

namespace ssx::online::ssx3::game {

void tQuadTreeNode::setLeafNode(unsigned int key, void* data)
{
    m_leaf.m_key = key;
    m_leaf.m_data = data;
}

void tQuadTreeNode::setSubNodes(unsigned short child0, unsigned short child1, unsigned short child2,
                                  unsigned short child3)
{
    m_subNode.m_children[0] = (child0 << 1) | 1;
    m_subNode.m_children[1] = (child1 << 1) | (m_subNode.m_children[1] & 1);
    m_subNode.m_children[2] = (child2 << 1) | (m_subNode.m_children[2] & 1);
    m_subNode.m_children[3] = (child3 << 1) | (m_subNode.m_children[3] & 1);
}

void tQuadTreeNode::init()
{
    m_leaf.m_data = static_cast<void*>(0); // PORT: ptr32
    m_leaf.m_key = 0;
}

cQuadTree::cQuadTree(unsigned int key, void* data, float x, float y, float size)
{
    m_freeNodes = 0;
    m_nodes = 0;
    m_numNodes = 0;
    m_numUsedNodes = 0;
    m_offsetX = x;
    m_offsetY = y;
    m_scale = 32768.0f / size;
    m_root = getFreeNode();
    m_pad = 0;
    m_nodes[m_root].setLeafNode(key, data);
    m_defaultNode.m_key = key;
    m_defaultNode.m_data = data;
}

void cQuadTree::resolve()
{
    m_nodes = reinterpret_cast<tQuadTreeNode*>(this + 1);
    m_freeNodes = m_nodes;
}

// A free node's first word is the index of the next free one; node 0 ends the list.
unsigned short cQuadTree::getFreeNode()
{
    if (m_freeNodes == m_nodes) {
        tQuadTreeNode* nodes = reinterpret_cast<tQuadTreeNode*>(
            new char[(m_numNodes + 0x400) * sizeof(tQuadTreeNode)]);
        if (m_nodes) {
            memcpy(nodes, m_nodes, m_numNodes * sizeof(tQuadTreeNode));
        }
        for (int i = m_numNodes; i < m_numNodes + 0x3FF; i++) {
            nodes[i].m_subNode.m_children[0] = i + 1;
        }
        tQuadTreeNode* last = &nodes[m_numNodes + 0x3FF];
        last->m_subNode.m_children[0] = 0;
        m_freeNodes = &nodes[m_numNodes];
        m_numNodes += 0x400;
        if (m_nodes) {
            delete[] m_nodes;
        }
        m_nodes = nodes;
    }
    unsigned short index = static_cast<unsigned int>(reinterpret_cast<char*>(m_freeNodes.get())
                                                     - reinterpret_cast<char*>(m_nodes.get())) / sizeof(tQuadTreeNode);
    m_freeNodes = &m_nodes[m_freeNodes->m_subNode.m_children[0]];
    m_numUsedNodes++;
    return index;
}

// A free node's first word is the index of the next free one.
void cQuadTree::setFreeNodes(unsigned short node0, unsigned short node1, unsigned short node2,
                              unsigned short node3)
{
    tQuadTreeNode* nodes = m_nodes;
    tQuadTreeNode* first = &nodes[node0];
    first->m_subNode.m_children[0] = node1;
    tQuadTreeNode* second = &nodes[node1];
    second->m_subNode.m_children[0] = node2;
    tQuadTreeNode* third = &nodes[node2];
    third->m_subNode.m_children[0] = node3;
    tQuadTreeNode* fourth = &nodes[node3];
    fourth->m_subNode.m_children[0] = m_freeNodes->m_subNode.m_children[0];
    m_freeNodes->m_subNode.m_children[0] = node0;
    m_numUsedNodes -= 4;
}

void cQuadTree::setData(float x, float y, float size, unsigned int key, void* data)
{
    float scale = m_scale;
    int cellX = static_cast<int>((x - m_offsetX) * scale);
    int cellY = static_cast<int>((y - m_offsetY) * scale);
    float width = size * scale;
    if (static_cast<unsigned int>(cellX) > 0x7FFF || static_cast<unsigned int>(cellY) > 0x7FFF) {
        return;
    }
    int depth = 0x8000 / static_cast<int>(width);
    setData(&m_nodes[m_root], cellX << 1, cellY << 1, depth, key, data);
}

// Splits leaves down to the wanted depth, and merges a branch whose four leaves end up equal.
void cQuadTree::setData(tQuadTreeNode* node, unsigned short bitsX, unsigned short bitsY, int depth,
                              unsigned int key, void* data)
{
    unsigned short index = static_cast<unsigned int>(reinterpret_cast<char*>(node)
                                                     - reinterpret_cast<char*>(m_nodes.get())) / sizeof(tQuadTreeNode);
    if (depth > 1) {
        if (!node->isSubNode()) {
            unsigned int leafKey = node->m_leaf.m_key;
            void* leafData = node->m_leaf.m_data;
            unsigned short children[4];
            children[0] = getFreeNode();
            children[1] = getFreeNode();
            children[2] = getFreeNode();
            children[3] = getFreeNode();
            node = &m_nodes[index];
            node->setSubNodes(children[0], children[1], children[2], children[3]);
            for (int i = 0; i < 4; i++) {
                m_nodes[node->getSubNode(i)].setLeafNode(leafKey, leafData);
            }
        }
        setData(&m_nodes[node->getSubNode(bitsX >> 15, bitsY >> 15)], bitsX << 1, bitsY << 1, depth >> 1, key, data);
        node = &m_nodes[index];
    } else {
        if (node->isSubNode()) {
            setFreeNodes(node->getSubNode(0), node->getSubNode(1), node->getSubNode(2), node->getSubNode(3));
        }
        node->setLeafNode(key, data);
    }
    if (node->isSubNode()
        && m_nodes[node->getSubNode(0)].m_leaf == m_nodes[node->getSubNode(1)].m_leaf
        && m_nodes[node->getSubNode(0)].m_leaf == m_nodes[node->getSubNode(2)].m_leaf
        && m_nodes[node->getSubNode(0)].m_leaf == m_nodes[node->getSubNode(3)].m_leaf) {
        setFreeNodes(node->getSubNode(0), node->getSubNode(1), node->getSubNode(2), node->getSubNode(3));
        node->setLeafNode(key, data);
    }
}

// Walks down from the root, one bit of each 15-bit coordinate per level.
const tQuadTreeLeafNode* cQuadTree::getLeaf(float x, float y) const
{
    int cellX = convertX(x);
    int cellY = convertY(y);
    if (static_cast<unsigned int>(cellX) > 0x7FFF || static_cast<unsigned int>(cellY) > 0x7FFF) {
        return &m_defaultNode;
    }
    unsigned short bitsX = static_cast<unsigned short>(cellX) << 1;
    unsigned short bitsY = static_cast<unsigned short>(cellY) << 1;
    const tQuadTreeNode* node = &m_nodes[m_root];
    while (node->isSubNode()) {
        node = &m_nodes[node->getSubNode(bitsX >> 15, bitsY >> 15)];
        bitsX <<= 1;
        bitsY <<= 1;
    }
    return node->getLeaf();
}

void cQuadTree::exportTree(char** data, int* size, void* context, float (*convertFloat)(float, void*),
                           unsigned int (*convert32)(unsigned int, void*),
                           unsigned short (*convert16)(unsigned short, void*)) const
{
    int i;
    *size = m_numUsedNodes * sizeof(tQuadTreeNode) + sizeof(cQuadTree);
    int* remap = new int[m_numNodes];
    for (i = 0; i < m_numNodes; i++) {
        remap[i] = -1;
    }
    *data = new char[*size];
    memset(*data, 0xDEADBEEF, *size);
    cQuadTree* tree = reinterpret_cast<cQuadTree*>(*data);
    *tree = *this;
    tQuadTreeNode* nodes = reinterpret_cast<tQuadTreeNode*>(tree + 1);
    int count = 0;
    exportNode(nodes, count, remap, &m_nodes[m_root]);
    for (i = 0; i < count; i++, nodes++) {
        if (nodes->isSubNode()) {
            nodes->setSubNodes(remap[nodes->getSubNode(0)], remap[nodes->getSubNode(1)],
                                 remap[nodes->getSubNode(2)], remap[nodes->getSubNode(3)]);
            nodes->m_subNode.m_children[0] = convert16(nodes->m_subNode.m_children[0], context);
            nodes->m_subNode.m_children[1] = convert16(nodes->m_subNode.m_children[1], context);
            nodes->m_subNode.m_children[2] = convert16(nodes->m_subNode.m_children[2], context);
            nodes->m_subNode.m_children[3] = convert16(nodes->m_subNode.m_children[3], context);
        } else {
            nodes->m_leaf.m_data = ps2_ptr_cast<void*>(convert32(ps2_ptr_cast<unsigned int>(nodes->m_leaf.m_data), context));
            nodes->m_leaf.m_key = convert32(nodes->m_leaf.m_key, context);
        }
    }
    tree->m_numNodes = 0;
    tree->m_freeNodes = 0;
    tree->m_defaultNode.m_key = convert32(m_defaultNode.m_key, context);
    tree->m_defaultNode.m_data = ps2_ptr_cast<void*>(convert32(ps2_ptr_cast<unsigned int>(m_defaultNode.m_data), context));
    tree->m_scale = convertFloat(tree->m_scale, context);
    tree->m_offsetX = convertFloat(tree->m_offsetX, context);
    tree->m_offsetY = convertFloat(tree->m_offsetY, context);
    tree->m_numUsedNodes = convert32(tree->m_numUsedNodes, context);
}

void cQuadTree::exportNode(tQuadTreeNode* out, int& count, int* remap, const tQuadTreeNode* node) const
{
    int i;

    out[count].m_leaf.m_key = node->m_leaf.m_key;
    out[count].m_leaf.m_data = node->m_leaf.m_data;
    remap[getNodeId(node)] = count++;
    if (node->isSubNode()) {
        for (i = 0; i < 4; i++) {
            exportNode(out, count, remap, &m_nodes[node->getSubNode(i)]);
        }
    }
}

// A node of the unnamed quadtree: four child links, each a node index shifted up by one with bit 0 set when the
// node has children. Size 0x8.
struct tQuadNode {
    unsigned short Children[4];
};
struct tQuadTree {
    char Unknown00[0x20];
    /* 0x20 */ tQuadNode* Nodes;
};

// Counts the node and the nodes below it (unnamed).
int countQuadTreeNodes(tQuadTree* tree, tQuadNode* node)
{
    int count = 1;
    if (node && (node->Children[0] & 1)) {
        for (int i = 0; i < 4; i++) {
            count += countQuadTreeNodes(tree, &tree->Nodes[node->Children[i] >> 1]);
        }
    }
    return count;
}

void func_002C2200() {}

void func_002C2208() {}

} // namespace ssx::online::ssx3::game
