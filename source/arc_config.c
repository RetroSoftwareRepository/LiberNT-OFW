#include "arc.h"
#include "runtime.h"

/* Minimal static ARC configuration tree. NT loaders mainly care that
 * GetChild/GetPeer/GetParent/GetComponent work and system component exists. */

static ARC_COMPONENT g_system = {
    .Class = SystemClass, .Type = 0, .Flags = 0, .Version = 0, .Revision = 0,
    .Key = 0, .AffinityMask = 0xffffffff, .ConfigurationDataSize = 0,
    .IdentifierLength = 12, .Identifier = "PowerPC"
};

static ARC_COMPONENT g_multi = {
    .Class = AdapterClass, .Type = MultiFunctionAdapter, .Flags = 0,
    .Version = 0, .Revision = 0, .Key = 0, .AffinityMask = 0xffffffff,
    .ConfigurationDataSize = 0, .IdentifierLength = 0, .Identifier = NULL
};

static ARC_COMPONENT g_disk_ctrl = {
    .Class = ControllerClass, .Type = DiskController, .Flags = 0,
    .Version = 0, .Revision = 0, .Key = 0, .AffinityMask = 0xffffffff,
    .ConfigurationDataSize = 0, .IdentifierLength = 0, .Identifier = NULL
};

static ARC_COMPONENT g_kbd_ctrl = {
    .Class = ControllerClass, .Type = KeyboardController, .Flags = 1 /* input */,
    .Version = 0, .Revision = 0, .Key = 0, .AffinityMask = 0xffffffff,
    .ConfigurationDataSize = 0, .IdentifierLength = 0, .Identifier = NULL
};

static ARC_COMPONENT g_ptr_ctrl = {
    .Class = ControllerClass, .Type = PointerController, .Flags = 1,
    .Version = 0, .Revision = 0, .Key = 0, .AffinityMask = 0xffffffff,
    .ConfigurationDataSize = 0, .IdentifierLength = 0, .Identifier = NULL
};

/* Simple fixed tree: system -> multi; multi -> disk/kbd/ptr as peers */
typedef struct node {
    ARC_COMPONENT *comp;
    struct node *parent;
    struct node *child;
    struct node *peer;
} node_t;

static node_t n_sys, n_multi, n_disk, n_kbd, n_ptr;
static int g_cfg_init = 0;

void arc_config_init(void) {
    if (g_cfg_init) return;
    memset(&n_sys, 0, sizeof(n_sys));
    memset(&n_multi, 0, sizeof(n_multi));
    memset(&n_disk, 0, sizeof(n_disk));
    memset(&n_kbd, 0, sizeof(n_kbd));
    memset(&n_ptr, 0, sizeof(n_ptr));

    n_sys.comp = &g_system; n_sys.child = &n_multi;
    n_multi.comp = &g_multi; n_multi.parent = &n_sys; n_multi.child = &n_disk;
    n_disk.comp = &g_disk_ctrl; n_disk.parent = &n_multi; n_disk.peer = &n_kbd;
    n_kbd.comp = &g_kbd_ctrl; n_kbd.parent = &n_multi; n_kbd.peer = &n_ptr;
    n_ptr.comp = &g_ptr_ctrl; n_ptr.parent = &n_multi;
    g_cfg_init = 1;
}

static node_t *find_node(ARC_COMPONENT *c) {
    node_t *all[] = { &n_sys, &n_multi, &n_disk, &n_kbd, &n_ptr };
    for (unsigned i = 0; i < ARRAY_SIZE(all); i++) if (all[i]->comp == c) return all[i];
    return NULL;
}

ARC_COMPONENT *arc_get_child(ARC_COMPONENT *component) {
    if (!component) return &g_system;
    node_t *n = find_node(component);
    return (n && n->child) ? n->child->comp : NULL;
}

ARC_COMPONENT *arc_get_peer(ARC_COMPONENT *component) {
    node_t *n = find_node(component);
    return (n && n->peer) ? n->peer->comp : NULL;
}

ARC_COMPONENT *arc_get_parent(ARC_COMPONENT *component) {
    node_t *n = find_node(component);
    return (n && n->parent) ? n->parent->comp : NULL;
}

ARC_COMPONENT *arc_get_component(const char *path) {
    (void)path;
    /* Minimal: return system for root requests. Real impl should parse path. */
    if (!path || !*path) return &g_system;
    return &g_system;
}
