// Copied from SSX 3 (the decomp's src/util/mergesort.h).
#ifndef UTIL_MERGESORT_H
#define UTIL_MERGESORT_H

#include "common.h"
#include "object/instancenode.h"

namespace ssx::online::ssx3::game {

// Orders instance records by resource ID (PSP name).
struct InstanceCompare {
    bool operator()(const tInstanceRecord* a, const tInstanceRecord* b) const { return a->m_RID.m_ID < b->m_RID.m_ID; }
};

// The recursive merge step behind mergesort (PSP template names).
template <class RandomIt, class Compare>
void mergesort__(RandomIt first, RandomIt last, RandomIt result, const Compare& comp)
{
    int count = last - first;
    if (count == 2) {
        if (comp(first[0], first[1])) {
            result[0] = first[0];
            result[1] = first[1];
        } else {
            result[0] = first[1];
            result[1] = first[0];
        }
        return;
    }

    // Sort the first half (the larger one) into the end of result and the rest into the start of the
    // input, then merge the two runs into result.
    RandomIt mid = first + (count + 1) / 2;
    RandomIt upper = result + count / 2;
    RandomIt end = result + count;
    if (count < 3) {
        *upper = *first;
    } else {
        mergesort__(first, mid, upper, comp);
    }
    if (count < 4) {
        *first = *mid;
    } else {
        mergesort__(mid, last, first, comp);
    }

    RandomIt low = first;
    RandomIt lowEnd = first + count / 2;
    RandomIt high = upper;
    RandomIt highEnd = upper + (count + 1) / 2;
    for (RandomIt out = result; out < end; out++) {
        if (low < lowEnd) {
            if (high < highEnd && comp(*high, *low)) {
                *out = *high++;
            } else {
                *out = *low++;
            }
        } else {
            *out = *high++;
        }
    }
}

// Sorts [first, last) into result; result is also the recursion's work space.
template <class RandomIt, class Compare>
void mergesort(RandomIt first, RandomIt last, RandomIt result, const Compare& comp)
{
    int count = last - first;
    if (count > 1) {
        mergesort__(first, last, result, comp);
    } else if (count == 1) {
        *result = *first;
    }
}

} // namespace ssx::online::ssx3::game

#endif /* UTIL_MERGESORT_H */
