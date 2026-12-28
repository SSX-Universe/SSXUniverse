// What the copied nodes run in (courseplay.h): SSX Online's own.
#include "object/courseplay.h"

#include "intersect/bxtree.h"
#include "intersect/tree.h"
#include "object/counternode.h"
#include "object/railmannode.h"
#include "object/scriptnode.h"
#include "object/spline3d.h"

#include <cmath>
#include <cstdlib>
#include <new>

namespace ssx::online::ssx1::game {

thread_local cCoursePlay* cCoursePlay::Playing = 0;

namespace {

const int kDeepest = 32; // scripts that run scripts
const int kMostCommands = 50000; // in a step; the busiest, at the start of a race, run some thousands
const size_t kMostBalls = 48; // of something that rolls

void resetFlags(tInstanceRecord* inst)
{
    unsigned int start = static_cast<unsigned int>(inst->m_iFlags) & INST_START_FLAGS;
    inst->m_iFlags = static_cast<int>(start | (start >> INST_START_SHIFT) | INST_DRAWN_BY_COURSE);
}

float length3(const t4Vector& v)
{
    return sqrtf(v.Vector.X * v.Vector.X + v.Vector.Y * v.Vector.Y + v.Vector.Z * v.Vector.Z);
}

bool meet(const cBoarder::tBall* a, size_t countA, const cBoarder::tBall* b, size_t countB, t4Vector& away, t4Vector& ipos)
{
    float deepest = 0.0f;
    for (size_t i = 0; i < countA; i++) {
        for (size_t j = 0; j < countB; j++) {
            t4Vector to = a[i].Center - b[j].Center;
            to.Vector.W = 0.0f;
            float distance = length3(to);
            float depth = a[i].Radius + b[j].Radius - distance;
            if (depth > deepest && distance > 1e-3f) {
                deepest = depth;
                away = to * (depth / distance);
                ipos = b[j].Center + to * ((b[j].Radius - depth * 0.5f) / distance);
            }
        }
    }
    return deepest > 0.0f;
}

} // namespace

void* cBxObjNode::operator new(size_t size)
{
    void* memory = malloc(size);
    if (!memory) {
        throw std::bad_alloc();
    }
    return memory;
}

// A node often goes in the middle of its own update, or while its neighbour still looks at it.
void cBxObjNode::operator delete(void* memory)
{
    if (memory && cCoursePlay::Playing) {
        cCoursePlay::Playing->Graves.push_back(memory);
    } else {
        free(memory);
    }
}

void cBoarder::give(tGift::tKind kind, float amount)
{
    if (IsHere || kind == tGift::kTime) { // the time is everybody's
        cCoursePlay::Playing->Gifts.push_back({ kind, AIIndex, amount });
    }
}

bool cBroadPhaseBox::touches(const cBoarder& rider) const
{
    return rider.IsKnown && rider.BoxMin.Vector.X <= Max.Vector.X && rider.BoxMax.Vector.X >= Min.Vector.X &&
           rider.BoxMin.Vector.Y <= Max.Vector.Y && rider.BoxMax.Vector.Y >= Min.Vector.Y &&
           rider.BoxMin.Vector.Z <= Max.Vector.Z && rider.BoxMax.Vector.Z >= Min.Vector.Z;
}

void cBallTree::load(tInstanceRecord* inst)
{
    Local.clear();
    bxSphereTree* tree = 0;
    if (inst->CollisionMethod == kCollision_SphereTree) {
        const tSphereTreeList& list = gCourseData.SphereTrees[inst->CollisionIndex];
        tree = list.Count > 0 ? &list.Trees[0] : 0;
    }
    if (tree) {
        tSphTreeInfo& info = *tree->treeInfo;
        std::vector<unsigned char> plain;
        const unsigned char* bits = info.bitTree;
        int size = tree->PlainSize;
        if (info.isCompressed) {
            plain.resize(1 << 18); // more than the checked trees have
            size = sphTreeUnRLE(plain.data(), info.cmpTree, static_cast<int>(plain.size()));
            bits = plain.data();
        }
        auto leaf = [](void* context, const t4Vector& center, float radius) {
            std::vector<cBoarder::tBall>& balls = *static_cast<std::vector<cBoarder::tBall>*>(context);
            if (balls.size() < 8192 && std::isfinite(length3(center)) && radius > 0.0f && radius < 1e5f) {
                balls.push_back({ center, radius });
            }
        };
        // As fine as few enough balls go.
        for (int depth = info.depth; depth >= 0; depth--) {
            Local.clear();
            tree->drawLeaves(depth, tree->transCenter, 0, 0, size, bits, leaf, &Local);
            if (Local.size() <= kMostBalls) {
                break;
            }
        }
        LocalCenter = tree->transCenter;
        CenterOfMass = info.centerOfMass;
        InvMomentOfInertia = info.invMomentOfInertia;
        Radius = info.levels[0].radius;
    }
    if (Local.empty() || Local.size() > kMostBalls || !(Radius > 0.0f && Radius < 1e5f)) {
        t4Vector middle = t4Vector((inst->m_fvMin + inst->m_fvMax) * 0.5f, 1.0f) - inst->getPosition();
        Radius = bracket(10.0f, length3(t4Vector(inst->m_fvMax, 1.0f) - t4Vector(inst->m_fvMin, 1.0f)) * 0.3f, 500.0f);
        LocalCenter = t4Vector(middle.Vector.X, middle.Vector.Y, middle.Vector.Z, 1.0f);
        Local.assign(1, { LocalCenter, Radius });
        CenterOfMass = asVector3(LocalCenter);
        float inverse = 2.5f / (Radius * Radius);
        InvMomentOfInertia = t3Matrix(inverse, 0.0f, 0.0f, 0.0f, inverse, 0.0f, 0.0f, 0.0f, inverse);
    }
    TransformAbs(inst->m_fmTransform);
}

void cBallTree::TransformAbs(const t4Matrix& matrix)
{
    Balls.resize(Local.size());
    for (size_t i = 0; i < Local.size(); i++) {
        t4Vector center = Local[i].Center;
        center.Vector.W = 1.0f;
        Balls[i] = { matrix * center, Local[i].Radius };
    }
    t4Vector center = LocalCenter;
    center.Vector.W = 1.0f;
    transCenter = matrix * center;
}

void cBallTree::addOffset(const t4Vector& offset)
{
    for (cBoarder::tBall& ball : Balls) {
        ball.Center += offset;
    }
    transCenter += offset;
}

bool cBallTree::IsTreeCollision(const cBallTree& other, t4Vector& away, t4Vector& ipos) const
{
    return meet(Balls.data(), Balls.size(), other.Balls.data(), other.Balls.size(), away, ipos);
}

bool cBallTree::IsRiderTreeCollision(const cBoarder& rider, t4Vector& away, t4Vector& ipos) const
{
    return meet(rider.Balls, std::size(rider.Balls), Balls.data(), Balls.size(), away, ipos);
}

cCoursePlay::cCoursePlay(cCourseData* course, size_t scriptBytes, const std::vector<tInstanceRecord*>& things, const std::vector<bool>& awake, int rails, cCourseGround* ground)
    : Course(course), Ground(ground), Instances(things), NumRails(rails), ActiveNodes(things.size()), ScriptBytes(scriptBytes)
{
    tEnter enter(*this);
    for (size_t i = 0; i < Instances.size(); i++) {
        Instances[i]->Number = static_cast<int>(i);
        resetFlags(Instances[i]);
        if (awake[i]) {
            Instances[i]->m_iFlags |= INST_GROUP_ACTIVE; // all of the course is in use for as long as a race lasts
        }
    }
    resetRails();
    cBxSortObjNode::init();
    BXrandom.init(); // every machine's race has the same chances
    AIrandom.init();
    // The same chances on every machine.
    AIrandom = cRandom();
    BXrandom = cRandom();
    Buckets.init(kNumBuckets);
}

cCoursePlay::~cCoursePlay()
{
    tEnter enter(*this);
    Buckets.purge();
    for (tInstanceRecord* inst : Instances) {
        resetFlags(inst);
    }
    resetRails();
    freeGraves();
}

void cCoursePlay::resetRails()
{
    for (int i = 0; i < NumRails; i++) {
        tSplineRecord* rail = getRailResource(Course, i);
        rail->Flags = rail->SavedFlags;
    }
}

bool cCoursePlay::isGone(const void* node) const
{
    for (const void* gone : Graves) {
        if (gone == node) {
            return true;
        }
    }
    return false;
}

void cCoursePlay::freeGraves()
{
    for (void* memory : Graves) {
        free(memory);
    }
    Graves.clear();
}

void cCoursePlay::update()
{
    tEnter enter(*this);
    Commands = 0;
    Ticks++;
    Buckets.updateBucket(kBucket_Objects);
    Buckets.updateBucket(kBucket_Emitters);
    // What the game's overlap manager finds: rollers that touch each other.
    std::vector<cRollerNode*> rollers;
    for (cBxObjNode* node = Buckets.first(kBucket_Objects); node; node = Buckets.next(node, kBucket_Objects)) {
        if (static_cast<cBxTypeObjNode*>(node)->isType(ATYPE_ROLLER)) {
            rollers.push_back(static_cast<cRollerNode*>(static_cast<cBxTypeObjNode*>(node)));
        }
    }
    for (size_t i = 0; i < rollers.size(); i++) {
        for (size_t j = i + 1; j < rollers.size(); j++) {
            t4Vector apart = rollers[i]->SphTree.transCenter - rollers[j]->SphTree.transCenter;
            // One that a script put out of the way meanwhile is no longer its instance's.
            if (length3(apart) < rollers[i]->SphTree.GetRadius() + rollers[j]->SphTree.GetRadius() && !(rollers[i]->isIdle() && rollers[j]->isIdle()) &&
                activeNode(rollers[i]->Instance) == rollers[i] && activeNode(rollers[j]->Instance) == rollers[j]) {
                rollers[i]->isIdle() ? rollers[j]->collideRoller(rollers[i]) : rollers[i]->collideRoller(rollers[j]);
            }
        }
    }
    freeGraves();
}

bool cCoursePlay::mayRun()
{
    return Deep <= kDeepest && ++Commands <= kMostCommands;
}

tScriptArgCommand* cCoursePlay::getCommand(const tScriptData* script, int offset) const
{
    const char* first = reinterpret_cast<const char*>(Course->Scripts);
    char* at = script->Commands;
    if (!at || offset < 0 || at < first) {
        return 0;
    }
    size_t from = static_cast<size_t>(at - first) + static_cast<size_t>(offset);
    if (from % 4 != 0 || from > ScriptBytes || ScriptBytes - from < sizeof(tScriptCommand)) {
        return 0;
    }
    tScriptCommand* command = reinterpret_cast<tScriptCommand*>(at + offset);
    if (command->Size < sizeof(tScriptCommand) || static_cast<size_t>(command->Size) > ScriptBytes - from) {
        return 0;
    }
    return static_cast<tScriptArgCommand*>(command);
}

} // namespace ssx::online::ssx1::game
