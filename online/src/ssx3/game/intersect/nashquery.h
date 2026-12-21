// Copied from SSX 3 (the decomp's src/intersect/nashquery.h).
#ifndef INTERSECT_NASHQUERY_H
#define INTERSECT_NASHQUERY_H

#include "intersect/nash.h"

namespace ssx::online::ssx3::game {

// The out-of-line bodies of the nash query templates (QueryHelper::help and the box test's helpX). Only the
// units that hold the retail copies include this: intersect/nash (the world's callbacks) and
// camera/trigger/triggeralgorithms (CameraCollisionCallback). Retail cameratriggerman, which runs the camera
// query, has no copy of its own, so the bodies can't be in nash.h.

namespace nash {
namespace privy {

// Runs a proximity test on the key's cell: an inside cell gets its whole subtree, a crossing one the crossing
// callback and then the test on each child.
template <class A, class B, class C>
void QueryHelper<A, B, C>::help(const A& crossingcallback, const B& insidecallback, const C& test, const Cell* cell,
                                const CellKey& key)
{
    ProximityResult result = test(key);
    if (result == inside) {
        cell->descend(insidecallback);
    } else if (result == crossing) {
        crossingcallback(*cell);
        if (key.level == 11) { // the smallest cells
            return;
        }
        CellKey child;
        child.level = key.level - 1;
        child.x = key.x * 2;
        child.y = key.y * 2;
        child.z = key.z * 2;
        if (cell->children[0][0][0]) {
            help(crossingcallback, insidecallback, test, cell->children[0][0][0], child);
        }
        child.x++;
        if (cell->children[1][0][0]) {
            help(crossingcallback, insidecallback, test, cell->children[1][0][0], child);
        }
        child.y++;
        if (cell->children[1][1][0]) {
            help(crossingcallback, insidecallback, test, cell->children[1][1][0], child);
        }
        child.x--;
        if (cell->children[0][1][0]) {
            help(crossingcallback, insidecallback, test, cell->children[0][1][0], child);
        }
        child.z++;
        if (cell->children[0][1][1]) {
            help(crossingcallback, insidecallback, test, cell->children[0][1][1], child);
        }
        child.x++;
        if (cell->children[1][1][1]) {
            help(crossingcallback, insidecallback, test, cell->children[1][1][1], child);
        }
        child.y--;
        if (cell->children[1][0][1]) {
            help(crossingcallback, insidecallback, test, cell->children[1][0][1], child);
        }
        child.x--;
        if (cell->children[0][0][1]) {
            help(crossingcallback, insidecallback, test, cell->children[0][0][1], child);
        }
    }
}

// Walks a cell that crosses the box's edge: the crossing callback gets the cell, then each child the box meets
// (cells grown by 0.2 of their size on every side) either goes whole to the inside callback, when the box holds
// it, or is walked in turn.
template <class A, class B>
void QueryHelper<A, B, tBoundBox>::helpX(const A& crossingcallback, const B& insidecallback, const tBoundBox& box, const Cell* cell,
                                         const CellKey& key)
{
    crossingcallback(*cell);
    if (key.level == 11) { // the smallest cells
        return;
    }
    CellKey child;
    child.level = key.level - 1;
    child.x = key.x * 2;
    child.y = key.y * 2;
    child.z = key.z * 2;
    float size = ipow2f(child.level);

    float lox0 = (child.x - 0.2f) * size;
    float hix0 = (child.x + 1 + 0.2f) * size;
    bool overlapx0 = box.MinPoint.x < hix0 && lox0 < box.MaxPoint.x;
    float lox1 = (child.x + 1 - 0.2f) * size;
    float hix1 = (child.x + 2 + 0.2f) * size;
    bool overlapx1 = box.MinPoint.x < hix1 && lox1 < box.MaxPoint.x;
    if (!overlapx0 && !overlapx1) {
        return;
    }
    float loy0 = (child.y - 0.2f) * size;
    float hiy0 = (child.y + 1 + 0.2f) * size;
    bool overlapy0 = box.MinPoint.y < hiy0 && loy0 < box.MaxPoint.y;
    float loy1 = (child.y + 1 - 0.2f) * size;
    float hiy1 = (child.y + 2 + 0.2f) * size;
    bool overlapy1 = box.MinPoint.y < hiy1 && loy1 < box.MaxPoint.y;
    if (!overlapy0 && !overlapy1) {
        return;
    }
    float loz0 = (child.z - 0.2f) * size;
    float hiz0 = (child.z + 1 + 0.2f) * size;
    bool overlapz0 = box.MinPoint.z < hiz0 && loz0 < box.MaxPoint.z;
    float loz1 = (child.z + 1 - 0.2f) * size;
    float hiz1 = (child.z + 2 + 0.2f) * size;
    bool overlapz1 = box.MinPoint.z < hiz1 && loz1 < box.MaxPoint.z;
    if (!overlapz0 && !overlapz1) {
        return;
    }
    bool insidex0 = box.MinPoint.x < lox0 && hix0 < box.MaxPoint.x;
    bool insidex1 = box.MinPoint.x < lox1 && hix1 < box.MaxPoint.x;
    bool insidey0 = box.MinPoint.y < loy0 && hiy0 < box.MaxPoint.y;
    bool insidey1 = box.MinPoint.y < loy1 && hiy1 < box.MaxPoint.y;
    bool insidez0 = box.MinPoint.z < loz0 && hiz0 < box.MaxPoint.z;
    bool insidez1 = box.MinPoint.z < loz1 && hiz1 < box.MaxPoint.z;

    const Cell* c;
    c = cell->children[0][0][0];
    if (c && overlapx0 && overlapy0 && overlapz0) {
        if (insidex0 && insidey0 && insidez0) {
            c->descend(insidecallback);
        } else {
            helpX(crossingcallback, insidecallback, box, c, child);
        }
    }
    child.z++;
    c = cell->children[0][0][1];
    if (c && overlapx0 && overlapy0 && overlapz1) {
        if (insidex0 && insidey0 && insidez1) {
            c->descend(insidecallback);
        } else {
            helpX(crossingcallback, insidecallback, box, c, child);
        }
    }
    child.y++;
    c = cell->children[0][1][1];
    if (c && overlapx0 && overlapy1 && overlapz1) {
        if (insidex0 && insidey1 && insidez1) {
            c->descend(insidecallback);
        } else {
            helpX(crossingcallback, insidecallback, box, c, child);
        }
    }
    child.z--;
    c = cell->children[0][1][0];
    if (c && overlapx0 && overlapy1 && overlapz0) {
        if (insidex0 && insidey1 && insidez0) {
            c->descend(insidecallback);
        } else {
            helpX(crossingcallback, insidecallback, box, c, child);
        }
    }
    child.x++;
    c = cell->children[1][1][0];
    if (c && overlapx1 && overlapy1 && overlapz0) {
        if (insidex1 && insidey1 && insidez0) {
            c->descend(insidecallback);
        } else {
            helpX(crossingcallback, insidecallback, box, c, child);
        }
    }
    child.z++;
    c = cell->children[1][1][1];
    if (c && overlapx1 && overlapy1 && overlapz1) {
        if (insidex1 && insidey1 && insidez1) {
            c->descend(insidecallback);
        } else {
            helpX(crossingcallback, insidecallback, box, c, child);
        }
    }
    child.y--;
    c = cell->children[1][0][1];
    if (c && overlapx1 && overlapy0 && overlapz1) {
        if (insidex1 && insidey0 && insidez1) {
            c->descend(insidecallback);
        } else {
            helpX(crossingcallback, insidecallback, box, c, child);
        }
    }
    child.z--;
    c = cell->children[1][0][0];
    if (c && overlapx1 && overlapy0 && overlapz0) {
        if (insidex1 && insidey0 && insidez0) {
            c->descend(insidecallback);
        } else {
            helpX(crossingcallback, insidecallback, box, c, child);
        }
    }
}

} // namespace privy
} // namespace nash

} // namespace ssx::online::ssx3::game

#endif
