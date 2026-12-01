#include "hash.h"

#define HASH_CELL_NUM 3

static unsigned int bucket_count(const tHash *table)
{
    return (table->max_buffer_sector + HASH_CELL_NUM - 1) / HASH_CELL_NUM;
}

static HASH_NODE **bucket_for(tHash *table, unsigned int group)
{
    return &table->nodeArray[(group % table->max_buffer_sector) / HASH_CELL_NUM];
}

/* Return the link to the matching entry, or the empty link at the end. */
static HASH_NODE **find_link(HASH_NODE **link, unsigned int group,
                             int is_parity, int raidID)
{
    while (*link != NULL) {
        buf_node *entry = (buf_node *)*link;
        if (entry->group == group && (!is_parity || entry->sub->raidNUM == raidID))
            break;
        link = &(*link)->next;
    }
    return link;
}

tHash *hash_create(int *freeFunc)
{
    if (!freeFunc)
        return NULL;

    tHash *table = malloc(sizeof(*table));
    if (table != NULL) {
        memset(table, 0, sizeof(*table));
        table->free = (void *)freeFunc;
        table->nodeArray = NULL;
    }
    return table;
}

int hash_add(tHash *table, HASH_NODE *node)
{
    if (!table || !node)
        return 0;

    if (table->nodeArray == NULL) {
        unsigned int count = bucket_count(table);
        table->nodeArray = malloc(sizeof(*table->nodeArray) * count);
        alloc_assert(table->nodeArray, "pHash->nodeArray");
        for (unsigned int i = 0; i < count; ++i)
            table->nodeArray[i] = NULL;
    }

    HASH_NODE **bucket = bucket_for(table, ((buf_node *)node)->group);
    node->next = *bucket;
    *bucket = node;
    table->count++;
    return 0;
}

HASH_NODE *hash_find(struct ssd_info *ssd, tHash *table, HASH_NODE *key,
                     int raidID, long *loc)
{
    if (loc != NULL)
        *loc = -1;
    if (!table || !table->count || !table->nodeArray)
        return NULL;

    unsigned int group = ((buf_node *)key)->group;
    HASH_NODE **bucket = bucket_for(table, group);
    HASH_NODE **link = find_link(bucket, group, group == ssd->stripe.checkLpn, raidID);
    HASH_NODE *match = *link;
    if (match == NULL)
        return NULL;

    if (loc != NULL) {
        long position = 0;
        for (buf_node *entry = table->buffer_head; entry != NULL; entry = entry->LRU_link_next) {
            if (entry == (buf_node *)match) {
                *loc = position;
                break;
            }
            ++position;
        }
    }

    /* Promote the hit within its hash bucket. The LRU list has separate links. */
    if (link != bucket) {
        *link = match->next;
        match->next = *bucket;
        *bucket = match;
    }
    return match;
}

int hash_del(struct ssd_info *ssd, tHash *table, HASH_NODE *key, int raidID)
{
    unsigned int group = ((buf_node *)key)->group;
    HASH_NODE **bucket = bucket_for(table, group);
    HASH_NODE **link = find_link(bucket, group, group == ssd->stripe.checkLpn, raidID);
    if (*link != NULL) {
        *link = (*link)->next;
        table->count--;
    }
    return 0;
}

void hash_node_free(tHash *table, HASH_NODE *node)
{
    if (table && node)
        table->free(node);
}

int hash_destroy(tHash *table)
{
    if (!table)
        return 0;

    if (table->nodeArray != NULL) {
        unsigned int count = bucket_count(table);
        for (unsigned int i = 0; i < count; ++i) {
            HASH_NODE *node = table->nodeArray[i];
            while (node != NULL) {
                HASH_NODE *next = node->next;
                free(node);
                node = next;
            }
        }
    }
    free(table->nodeArray);
    free(table);
    return 0;
}
