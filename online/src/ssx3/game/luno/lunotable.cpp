// Copied from SSX 3 (the decomp's src/luno/lunotable.cpp).
#include "common.h"
#include "outside.h"
#include "luno/lunotable.h"

namespace ssx::online::ssx3::game {

luno::cLunoTableData::~cLunoTableData()
{
    delete[] Entries;
}

luno::cLunoTable::cLunoTable(int size)
{
    Data = 0;
    constructTable(size);
}

// Tables share their data.
luno::cLunoTable::cLunoTable(const luno::cLunoTable& other)
{
    Data = other.Data;
    Data->RefCount++;
}

// Tables share their data; the last reference frees it.
luno::cLunoTable::~cLunoTable()
{
    if (--Data->RefCount == 0) {
        destroyTable();
    }
}

// Allocates the table's data and its entry array; the hash modulus is size - 1.
void luno::cLunoTable::constructTable(int size)
{
    Data = new (kOnlineClear) cLunoTableData;
    Data->Entries = new (kOnlineClear) cLunoTableEntry[size];
    Data->Modulus = size - 1;
    Data->RefCount = 1;
}

void luno::cLunoTable::destroyTable()
{
    delete Data;
    Data = 0;
}

void luno::cLunoTable::emptyTable()
{
    delete[] Data->Entries;
    Data->Entries = new (kOnlineClear) cLunoTableEntry[Data->Modulus + 1];
}

// Tables share their data by reference count; the old data goes when its last table lets go.
luno::cLunoTable& luno::cLunoTable::operator=(const luno::cLunoTable& other)
{
    if (Data != other.Data) {
        if (Data && --Data->RefCount == 0) {
            destroyTable();
        }
        Data = other.Data;
        Data->RefCount++;
    }
    return *this;
}

// get for an index key: each entry is compared with a temporary index value.
const luno::cLunoVar& luno::cLunoTable::get(unsigned int index) const
{
    const cLunoTableEntry* entry = &Data->Entries[index % Data->Modulus];
    if (entry->Value.Type != kLunoVarNil) {
        do {
            if (entry->Index == cLunoVar(index)) {
                return entry->Value;
            }
            entry = entry->Next;
        } while (entry);
    }
    return gLunoNil;
}

// Looks the key up in its hash bucket's chain; nil if it isn't there.
const luno::cLunoVar& luno::cLunoTable::get(const luno::cLunoVar& index) const
{
    const cLunoTableEntry* entry = &Data->Entries[static_cast<unsigned int>(index.Int) % Data->Modulus];
    if (entry->Value.Type != kLunoVarNil) {
        do {
            if (entry->Index == index) {
                return entry->Value;
            }
            entry = entry->Next;
        } while (entry);
    }
    return gLunoNil;
}

// Stores value under index in the key's hash bucket chain; storing nil removes a chained entry.
void luno::cLunoTable::set(const luno::cLunoVar& index, const luno::cLunoVar& value)
{
    if (!index.isNil()) {
        cLunoTableEntry* entry = &Data->Entries[index.asIndex() % Data->Modulus];
        if (entry->isNil()) {
            entry->setIndex(index);
            entry->setValue(value);
        } else if (entry->getIndex() == index) {
            entry->setValue(value);
        } else {
            cLunoTableEntry* prev = entry;
            while ((entry = prev->getNext()) != 0) {
                if (entry->getIndex() == index) {
                    entry->setValue(value);
                    if (entry->isNil()) {
                        prev->setNext(entry->getNext());
                        delete entry;
                    }
                    return;
                }
                prev = entry;
            }
            if (!value.isNil()) {
                prev->setNext(new cLunoTableEntry(index, value));
            }
        }
    }
}

// Saves the table's state, the number of entries in use, then each one's key and value.
// Replaces the entries with the saved ones. The first 8 bytes of the table's data are saved as they are.

} // namespace ssx::online::ssx3::game
