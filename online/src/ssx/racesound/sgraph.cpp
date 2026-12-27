// Copied from SSX (2000)'s decomp (snd/cmn/sgraph.cpp): changed only to run in SSX Online (// ONLINE:).
#include "sgraph.h"

namespace ssx::online::ssx1::sound {
// Streams that play a graph of pieces of one file: each node lists the nodes that can follow it, by a key, and a
// table gives the node to jump to for a key. The library's names for these are not known: SSX Tricky and SSX 3
// have nothing like it, so the file's name is descriptive too.

struct SNDGRAPHNODE {
    /* 0x00 */ unsigned char row;            // its row in the jump table
    /* 0x01 */ unsigned char numtransitions;
    /* 0x02 */ unsigned char repeats;
    /* 0x03 */ char Unknown03;
    struct {
        signed char keymin;
        signed char keymax;
        unsigned char node;
    } /* 0x04 */ transition[8];
};

struct SNDGRAPHHEADER {
    /* 0x00 */ char Unknown00[4];
    /* 0x04 */ unsigned char repeats;  // whether the nodes' repeat counts are used
    /* 0x05 */ unsigned char start;
    /* 0x06 */ unsigned char numnodes;
    /* 0x07 */ unsigned char numkeys;
    /* 0x08 */ char Unknown08[3];
    /* 0x0B */ unsigned char numrows;
    /* 0x0C */ SNDGRAPHNODE node[1]; // then the jump table and the file offset of each node
};

struct SNDGRAPHJUMP {
    short node; // -1 for none
    short mode; // 1: at once
};

struct SNDGRAPHREQUEST {
    int node;
    int request;
};

struct SNDGRAPH {
    /* 0x00 */ unsigned short leadtime; // the next piece is queued below this many buffered milliseconds
    /* 0x02 */ short current;
    /* 0x04 */ unsigned char repeats;
    /* 0x05 */ unsigned char left; // plays left of the current node
    /* 0x06 */ signed char key;
    /* 0x07 */ signed char ended;
    /* 0x08 */ unsigned char numrequests;
    /* 0x09 */ unsigned char nextrequest;
    /* 0x0C */ int request;
    /* 0x10 */ unsigned char* jumptable;
    /* 0x14 */ unsigned char* offsets; // ONLINE: four bytes each, wherever they lie
    /* 0x18 */ char name[0x80];
    /* 0x98 */ SNDGRAPHJUMP jump;
    /* 0x9C */ SNDGRAPHJUMP nextjump;
    /* 0xA0 */ SNDGRAPHHEADER* header;
    /* 0xA4 */ SNDGRAPHNODE* nodes;
    /* 0xA8 */ int stream;
    /* 0xAC */ SNDGRAPHREQUEST* requests;
};

// ONLINE: the library's big-endian number, wherever it lies.
static inline int SNDI_getb(const void* at, int size)
{
    const unsigned char* p = static_cast<const unsigned char*>(at);
    unsigned int value = 0;
    for (int i = 0; i < size; i++) {
        value = value << 8 | p[i];
    }
    return static_cast<int>(value);
}

extern SNDGRAPH* gSndGraphs[8];
void SNDGRAPH_queuenext(int index);
void SNDGRAPH_server(void);
int SNDGRAPH_destroyall(void);

static inline SNDGRAPH* getgraph(int index)
{
    if (static_cast<unsigned int>(index) >= 8) {
        return 0;
    }
    return gSndGraphs[index];
}

static inline int numgraphs(void)
{
    int count = 0;
    int i;

    for (i = 0; i < 8; i++) {
        if (gSndGraphs[i] != 0) {
            count++;
        }
    }
    return count;
}

// Whether the piece queued last is playing out, so the next one is due.
static inline int ispieceover(SNDGRAPH* graph)
{
    SNDREQUESTSTATUS status;

    SNDSTRM_requeststatus(graph->request, &status);
    int over = 1;

    if (status.state != REQUESTSTATE_FINISHED) {
        over = status.state == REQUESTSTATE_PLAYING && status.timebuffered >= status.timetoend;
    }
    return over;
}

// Picks the next node (the jump asked for, else a transition for the key once the repeats are done) and queues it.
void SNDGRAPH_queuenext(int index)
{
    SNDGRAPH* graph = gSndGraphs[index];
    int request;
    int i;

    if (graph->jump.node >= 0 && graph->jump.node < graph->header->numkeys && graph->header->numrows) { // ONLINE: of those there are
        graph->current =
            graph->jumptable[graph->nodes[graph->current].row * graph->header->numkeys + graph->jump.node];
        if (graph->repeats == 0) {
            graph->left = 1;
        } else {
            graph->left = graph->nodes[graph->current].repeats;
        }
        graph->jump = graph->nextjump;
        graph->nextjump.mode = 0;
        graph->nextjump.node = -1;
    } else if (--graph->left == 0) {
        for (i = 0; i < graph->nodes[graph->current].numtransitions; i++) {
            SNDGRAPHNODE* node = &graph->nodes[graph->current];

            if (graph->key >= node->transition[i].keymin && graph->key <= node->transition[i].keymax) {
                graph->current = node->transition[i].node;
                if (graph->repeats == 0) {
                    graph->left = 1;
                } else {
                    graph->left = graph->nodes[graph->current].repeats;
                }
                break;
            }
        }
    }
    request = SNDSTRM_queuefile(graph->stream, 100, graph->name, SNDI_getb(&graph->offsets[(graph->current) * 4], 4));
    graph->request = request;
    if (request >= 0) {
        graph->requests[graph->nextrequest].request = request;
        graph->requests[graph->nextrequest].node = graph->current;
        if (++graph->nextrequest >= graph->numrequests) {
            graph->nextrequest = 0;
        }
        if (graph->nodes[graph->current].numtransitions == 0 && graph->jump.node < 0) {
            graph->ended = 1;
        }
    }
}

// Creates a graph player in a buffer, which also holds its stream, and queues the start node.
int SNDGRAPH_play(SNDGRAPHHEADER* header, const char* name, int leadtime, SNDPLAYOPTS* opts, int requests,
                             int packets, void* buffer, int size)
{
    SNDGRAPH* graph;
        int index;
    int i;

    for (index = 0; index < 8; index++) {
        if (gSndGraphs[index] == 0) {
            goto found;
        }
    }
    return SNDERR_QUEUEFULL;
found:
    graph = static_cast<SNDGRAPH*>(buffer);
    graph->header = header;
    buffer = static_cast<char*>(buffer) + sizeof(SNDGRAPH); // PORT: 0xB0 on the PS2
    graph->requests = static_cast<SNDGRAPHREQUEST*>(buffer);
    buffer = static_cast<char*>(buffer) + requests * sizeof(SNDGRAPHREQUEST);
    size -= sizeof(SNDGRAPH); // PORT
    size -= requests * sizeof(SNDGRAPHREQUEST);
    graph->repeats = header->repeats;
    graph->nodes = header->node;
    graph->jumptable = ps2_ptr_cast<unsigned char*>(&graph->nodes[header->numnodes]);
    graph->offsets = graph->jumptable + header->numrows * header->numkeys;
    graph->leadtime = leadtime;
    graph->jump.node = -1;
    graph->nextjump.node = -1;
    graph->jump.mode = 0;
    graph->nextjump.mode = 0;
    graph->ended = 0;
    graph->key = 0;
    graph->current = header->start;
    graph->numrequests = requests;
    for (i = 0; i < graph->numrequests; i++) {
        graph->requests[i].request = -1;
        graph->requests[i].node = 0;
    }
    snprintf(graph->name, sizeof(graph->name), "%s", name);
    graph->stream = SNDSTRM_create(opts, requests, packets, buffer, size);
    if (graph->stream < 0) {
        return graph->stream;
    }
    graph->request =
        SNDSTRM_queuefile(graph->stream, 100, name, SNDI_getb(&graph->offsets[(graph->current) * 4], 4));
    graph->requests[0].request = graph->request;
    graph->requests[0].node = graph->current;
    graph->nextrequest = 1;
    if (graph->repeats == 0) {
        graph->left = 1;
    } else {
        graph->left = graph->nodes[graph->current].repeats;
    }
    gSndGraphs[index] = graph;
    if (numgraphs() == 1) {
        SNDSYS_add100hzclient(SNDGRAPH_server);
    }
    return index;
}

// Jumps to the node the table gives for a key, at once.
int SNDGRAPH_gotokey(int index, int key)
{
    SNDGRAPH* graph;
    int node;
    int request;

    graph = getgraph(index);
    if (graph == 0 || key < 0 || key >= graph->header->numkeys || !graph->header->numrows) { // ONLINE
        return SNDERR_BADPARAM;
    }
    SNDSYS_entercritical();
    node = graph->jumptable[graph->nodes[graph->current].row * graph->header->numkeys + key];
    request = SNDSTRM_replacefile(graph->stream, 100, graph->name, SNDI_getb(&graph->offsets[(node) * 4], 4));
    graph->request = request;
    if (request >= 0) {
        graph->current = node;
        if (graph->repeats == 0) {
            graph->left = 1;
        } else {
            graph->left = graph->nodes[node].repeats;
        }
        graph->jump.mode = 0;
        graph->requests[0].request = graph->request;
        graph->nextjump.mode = 0;
        graph->jump.node = -1;
        graph->requests[0].node = graph->current;
        graph->nextrequest = 1;
        graph->nextjump.node = -1;
        SNDSYS_leavecritical();
        return 0;
    }
    SNDSYS_leavecritical();
    return SNDERR_BANKLOCKED;
}

int SNDGRAPH_overhead(int requests, int packets)
{
    int size = SNDSTRM_overhead(requests, packets) + sizeof(SNDGRAPH); // PORT

    return size + requests * sizeof(SNDGRAPHREQUEST);
}

int SNDGRAPH_setleadtime(int index, int leadtime)
{
    SNDGRAPH* graph;

    graph = getgraph(index);
    if (graph == 0) {
        return SNDERR_BADPARAM;
    }
    graph->leadtime = leadtime;
    return 0;
}

// The node playing and that piece's length in milliseconds.
int SNDGRAPH_getplayingnode(int index, int* out)
{
    SNDGRAPH* graph;
    SNDSTREAMSTATUS stream;
    SNDREQUESTSTATUS request;
    int result;
    int i;

    out[0] = -1;
    out[1] = 0;
    graph = getgraph(index);
    if (graph == 0) {
        return SNDERR_BADPARAM;
    }
    SNDSYS_entercritical();
    result = SNDSTRM_status(graph->stream, &stream);
    if (result >= 0) {
        result = SNDSTRM_requeststatus(stream.currentrequest, &request);
        if (result >= 0) {
            out[1] = request.currenttime + request.timetoend;
            for (i = 0; i < graph->numrequests; i++) {
                if (graph->requests[i].request == stream.currentrequest) {
                    out[0] = graph->requests[i].node;
                    goto done;
                }
            }
            result = -1;
        }
    }
done:
    SNDSYS_leavecritical();
    return result;
}

int SNDGRAPH_getstream(int index)
{
    SNDGRAPH* graph;

    graph = getgraph(index);
    if (graph == 0) {
        return SNDERR_BADPARAM;
    }
    return graph->stream;
}

int SNDGRAPH_setkey(int index, int key)
{
    SNDGRAPH* graph;

    graph = getgraph(index);
    if (graph == 0) {
        return SNDERR_BADPARAM;
    }
    graph->key = key;
    return 0;
}

// Asks for a jump.
int SNDGRAPH_jump(int index, int node, int mode)
{
    SNDGRAPH* graph;

    graph = getgraph(index);
    if (graph == 0) {
        return SNDERR_BADPARAM;
    }
    if (mode == 1) {
        graph->jump.node = node;
        graph->jump.mode = mode;
        graph->nextjump.node = -1;
        graph->nextjump.mode = 0;
    } else if (graph->jump.mode == 1) {
        graph->nextjump.node = node;
        graph->nextjump.mode = mode;
    } else {
        graph->jump.node = node;
        graph->jump.mode = mode;
    }
    return 0;
}

// Destroys a graph and its stream. The last one takes the graphs' server away too.
int SNDGRAPH_destroy(int index)
{
    SNDGRAPH* graph;

    graph = getgraph(index);
    if (graph == 0) {
        return SNDERR_BADPARAM;
    }
    int stream = graph->stream; // read before the slot is cleared, as retail does
    gSndGraphs[index] = 0;
    SNDSTRM_destroy(stream);
    if (numgraphs() == 0) {
        SNDSYS_remove100hzclient(SNDGRAPH_server);
    }
    return 0;
}

int SNDGRAPH_destroyall(void)
{
    int i;

    for (i = 0; i < 8; i++) {
        SNDGRAPH_destroy(i);
    }
    return 0;
}

SNDGRAPH* SNDGRAPH_getgraph(int index)
{
    return getgraph(index);
}

// Whether the piece that was started last is over, or everything left of it is already buffered.
int SNDGRAPH_ispieceover(SNDGRAPH* graph)
{
    SNDREQUESTSTATUS status;

    SNDSTRM_requeststatus(graph->request, &status);
    if (status.state == REQUESTSTATE_FINISHED) {
        return 1;
    }
    if (status.state == REQUESTSTATE_PLAYING && status.timebuffered >= status.timetoend) {
        return 1;
    }
    return 0;
}

int SNDGRAPH_numgraphs(void)
{
    return numgraphs();
}

// The graphs' server: queues the next piece of each that is running low.
void SNDGRAPH_server(void)
{
    int i;
    SNDSTREAMSTATUS status;

    for (i = 0; i < 8; i++) {
        SNDGRAPH* graph = gSndGraphs[i];

        if (graph != 0 && !graph->ended && ispieceover(graph)) {
            SNDSTRM_status(graph->stream, &status);
            if (status.timebuffered < graph->leadtime) {
                SNDGRAPH_queuenext(i);
            }
        }
    }
}

// The unit's initialised data (retail's values; scripts/check_data.py compares them).
SNDGRAPH* gSndGraphs[8] = { 0 };

} // namespace ssx::online::ssx1::sound
