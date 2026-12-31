// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// xhci.c: USB controller following the xHCI standard, without interrupts
//
// We write requests to rings in memory and "ring the doorbell". The controller
// works through them by itself and puts the answers into a ring of their own,
// the event ring. All of this memory is uncached (see mmu.h), so both sides
// always see the same
//
// The Pi 4 has one controller, the Pi 5 has two. Their ports are numbered
// consecutively. A device may see our memory at other addresses than the
// processor, so everything it reads goes through to_bus()

#include "mmu.h"
#include "timer.h"
#include "xhci.h"

#define REG(address) (*(volatile uint32_t *)(address))

// fixed properties, from base
#define STRUCTURE1  0x04        // slots for devices, ports
#define STRUCTURE2  0x08        // working memory it wants
#define CAPABILITY  0x10
#define DOORBELLS   0x14
#define RUNTIME     0x18

// operation, from operational
#define COMMAND     0x00
#define STATUS      0x04
#define PAGE_SIZE   0x08
#define COMMANDS    0x18        // address of the command ring
#define DEVICES     0x30        // address of the device table
#define CONFIG      0x38
#define PORT(n)     (0x400 + ((n) - 1) * 16)

// event ring, from runtime
#define EVENT_SIZE  0x28
#define EVENT_TABLE 0x30
#define EVENT_NEXT  0x38

#define RUN         (1u << 0)   // COMMAND
#define RESET       (1u << 1)
#define HALTED      (1u << 0)   // STATUS
#define NOT_READY   (1u << 11)

#define PORT_CONNECTED (1u << 0)
#define PORT_ENABLED   (1u << 1)
#define PORT_RESET     (1u << 4)
#define PORT_POWER     (1u << 9)
#define PORT_CHANGES   (0x7Fu << 17)    // writing 1 clears it
#define PORT_PLUGGED   (1u << 17)       // plugged in or removed
#define PORT_RESET_DONE (1u << 21)
#define PORT_KEEP      0x4E00FFE9u & ~PORT_RESET    // keep when writing

// Types of requests and events
#define TRB(type)        ((uint32_t)(type) << 10)
#define TRB_TYPE(c)      ((c) >> 10 & 63)
#define NORMAL           TRB(1)
#define SETUP_STAGE      TRB(2)
#define DATA_STAGE       TRB(3)
#define STATUS_STAGE     TRB(4)
#define LINK             TRB(6)
#define ENABLE_SLOT      TRB(9)
#define DISABLE_SLOT     TRB(10)
#define ADDRESS_DEVICE   TRB(11)
#define CONFIGURE        TRB(12)
#define EVALUATE         TRB(13)
#define RESET_ENDPOINT   TRB(14)
#define STOP_ENDPOINT    TRB(15)
#define SET_POSITION     TRB(16)
#define NO_OPERATION     TRB(23)
#define TRANSFER_EVENT   32
#define COMMAND_EVENT    33

#define CYCLE            (1u << 0)
#define TOGGLE           (1u << 1)      // LINK: bit 0 is inverted
#define SHORT_EVENT      (1u << 2)      // report if less arrived
#define REPORT           (1u << 5)      // report when done
#define IMMEDIATE        (1u << 6)      // the data is in the request
#define TO_US            (1u << 16)

// Results
#define SUCCESS          1
#define STALLED          6
#define SHORT_PACKET     13

// ---- Memory the controller reads and writes ----

#define MAX_SLOTS   32
#define RING_SIZE   64
#define EVENTS      256
#define MAX_SCRATCH 64
#define PAGE        4096
#define CONTROLLERS 2

// These two are for all controllers together
static FOR_DEVICES(PAGE) uint8_t scratch[MAX_SCRATCH][PAGE];
static FOR_DEVICES(PAGE) uint8_t input[PAGE];               // input context
static FOR_DEVICES(2048) uint8_t contexts[CONTROLLERS][MAX_SLOTS + 1][2048];
static FOR_DEVICES(1024) struct trb rings[CONTROLLERS][MAX_SLOTS + 1][4]
                                         [RING_SIZE];
static FOR_DEVICES(1024) struct trb command_trbs[CONTROLLERS][RING_SIZE];
static FOR_DEVICES(4096) struct trb events[CONTROLLERS][EVENTS];
// Each table has to start at a multiple of 64 bytes, so their sizes are such, too
static FOR_DEVICES(64)   uint64_t device_table[CONTROLLERS][MAX_SLOTS + 8];
static FOR_DEVICES(64)   uint64_t scratch_table[CONTROLLERS][MAX_SCRATCH];
static FOR_DEVICES(64)   uint32_t event_table[CONTROLLERS][16];

static struct controller {
    uintptr_t   base, operational, runtime, doorbells;
    uint64_t    offset;                     // from our addresses to its own
    struct ring commands;
    uint32_t    event_next, event_cycle;
    uint32_t    context_size;               // 32 or 64 bytes
    int         ports;
    struct usb_device *devices[MAX_SLOTS + 1];
    struct {
        int      done;
        uint32_t code, slot;
    } answer;                               // for the last command
} controllers[CONTROLLERS];
static int      controller_count = 0;
static uint32_t scratch_used = 0;

static struct controller *controller_of(const struct usb_device *d)
{
    return &controllers[d->controller];
}

static uint64_t to_bus(const struct controller *c, const volatile void *p)
{
    return (uintptr_t)p + c->offset;
}

// Which controller has this port? Its own number for the port replaces *port
static struct controller *find_port(int *port)
{
    struct controller *c = controllers;
    while (c < &controllers[controller_count - 1] && *port > c->ports)
        *port -= c++->ports;
    return c;
}

static void barrier(void)
{
    asm volatile("dsb sy" : : : "memory");
}

static void clear(void *p, uint32_t n)
{
    uint64_t *q = p;
    for (n /= 8; n > 0; n--) *q++ = 0;
}

static void write64(uintptr_t address, uint64_t value)
{
    REG(address)     = value;
    REG(address + 4) = value >> 32;
}

static int wait_for(uintptr_t address, uint32_t mask, uint32_t value,
                    uint32_t us)
{
    uint64_t start = micros();
    while ((REG(address) & mask) != value)
        if (micros() - start > us) return -1;
    return 0;
}

// ---- Rings ----

static void ring_init(const struct controller *c, struct ring *r,
                      struct trb *trbs)
{
    clear(trbs, RING_SIZE * sizeof *trbs);
    r->trbs  = trbs;
    r->bus   = to_bus(c, trbs);
    r->next  = 0;
    r->cycle = 1;
}

// Append a request, returns its address as the controller sees it. address is
// one of the bus, too
static uint64_t ring_add(struct ring *r, uint64_t address, uint32_t status,
                         uint32_t control)
{
    uint64_t bus = r->bus + r->next * sizeof(struct trb);
    struct trb *t = &r->trbs[r->next++];
    t->low    = address;
    t->high   = address >> 32;
    t->status = status;
    barrier();
    *(volatile uint32_t *)&t->control = control | r->cycle;

    if (r->next == RING_SIZE - 1) {         // the last slot is the link
        struct trb *l = &r->trbs[r->next];
        l->low    = r->bus;
        l->high   = r->bus >> 32;
        l->status = 0;
        barrier();
        // If another request belongs to it, it goes on without a pause
        *(volatile uint32_t *)&l->control = LINK | TOGGLE | r->cycle
                                            | (control & 1u << 4);
        r->next   = 0;
        r->cycle ^= 1;
    }
    return bus;
}

static void ring_bell(const struct controller *c, uint32_t slot,
                      uint32_t target)
{
    barrier();
    REG(c->doorbells + slot * 4) = target;
}

// ---- Events ----

static void handle_transfer(struct controller *c, uint64_t address,
                            uint32_t status, uint32_t control)
{
    uint32_t slot = control >> 24, index = control >> 16 & 31;
    struct usb_device *d = slot <= MAX_SLOTS ? c->devices[slot] : 0;
    if (!d) return;

    struct endpoint *e = index == d->control.index ? &d->control
                       : index == d->in.index      ? &d->in
                       : index == d->out.index     ? &d->out
                       : index == d->mouse.index   ? &d->mouse : 0;
    if (!e) return;
    uint32_t code = status >> 24;
    if (e->report) {
        if (code != SUCCESS && code != SHORT_PACKET) {
            e->failed = 1;
            return;
        }
        // Deliver a packet, then queue the buffer again
        const struct trb *t = (const struct trb *)(uintptr_t)(address
                                                                - c->offset);
        uint64_t data = t->low | (uint64_t)t->high << 32;
        uint32_t size = t->status;
        e->report(e, (const uint8_t *)(uintptr_t)(data - c->offset),
                  size - (status & 0xFFFFFF));
        ring_add(&e->ring, data, size, NORMAL | REPORT | SHORT_EVENT);
        ring_bell(c, slot, index);
        return;
    }
    // For control transfers, data and completion report separately
    if (address != e->last && code == SHORT_PACKET) {
        e->left = status & 0xFFFFFF;
        return;
    }
    if (address != e->last && code == SUCCESS) return;
    if (e != &d->control || code != SUCCESS) e->left = status & 0xFFFFFF;
    e->code = code;
    e->done = 1;
}

// fetch all waiting events
static void poll(struct controller *c)
{
    struct trb *ring = events[c - controllers];
    int any = 0;
    for (;;) {
        volatile struct trb *t = &ring[c->event_next];
        uint32_t control = t->control;
        if ((control & CYCLE) != c->event_cycle) break;
        barrier();                          // first bit 0, then the rest
        uint64_t address = t->low | (uint64_t)t->high << 32;

        if (TRB_TYPE(control) == TRANSFER_EVENT) {
            handle_transfer(c, address, t->status, control);
        } else if (TRB_TYPE(control) == COMMAND_EVENT) {
            c->answer.code = t->status >> 24;
            c->answer.slot = control >> 24;
            c->answer.done = 1;
        }
        any = 1;
        if (++c->event_next == EVENTS) {
            c->event_next = 0;
            c->event_cycle ^= 1;
        }
    }
    if (any)                                // bit 3 acknowledges it
        write64(c->runtime + EVENT_NEXT,
                to_bus(c, &ring[c->event_next]) | 1 << 3);
}

void xhci_poll(void)
{
    for (int i = 0; i < controller_count; i++) poll(&controllers[i]);
}

// Command to the controller, 0 = OK
static int command(struct controller *c, uint64_t address, uint32_t control)
{
    c->answer.done = 0;
    ring_add(&c->commands, address, 0, control);
    ring_bell(c, 0, 0);
    uint64_t start = micros();
    while (!c->answer.done) {
        poll(c);
        if (micros() - start > 2000000) return -1;
    }
    return c->answer.code == SUCCESS ? 0 : -1;
}

// ---- Starting the controller ----

int xhci_stop(uintptr_t base)
{
    uintptr_t operational = base + (REG(base) & 0xFF);
    REG(operational + COMMAND) &= ~RUN;
    return wait_for(operational + STATUS, HALTED, HALTED, 100000);
}

int xhci_init(uintptr_t base, uint64_t offset)
{
    if (controller_count == CONTROLLERS) return -1;
    int n = controller_count;
    struct controller *c = &controllers[n];
    uintptr_t operational = base + (REG(base) & 0xFF);
    uintptr_t runtime     = base + (REG(base + RUNTIME) & ~31u);
    c->base         = base;
    c->operational  = operational;
    c->runtime      = runtime;
    c->doorbells    = base + (REG(base + DOORBELLS) & ~3u);
    c->offset       = offset;
    c->ports        = REG(base + STRUCTURE1) >> 24;
    c->context_size = REG(base + CAPABILITY) & 1u << 2 ? 64 : 32;

    if (xhci_stop(base) != 0) return -1;
    REG(operational + COMMAND) |= RESET;
    if (wait_for(operational + COMMAND, RESET, 0, 1000000) != 0) return -1;
    if (wait_for(operational + STATUS, NOT_READY, 0, 1000000) != 0) return -1;
    if (!(REG(operational + PAGE_SIZE) & 1)) return -1;     // 4 KB

    uint32_t slots = REG(base + STRUCTURE1) & 0xFF;
    REG(operational + CONFIG) = slots < MAX_SLOTS ? slots : MAX_SLOTS;

    // Working memory for it, slot 0 of the device table refers to it
    uint32_t s2 = REG(base + STRUCTURE2);
    uint32_t count = (s2 >> 21 & 31) << 5 | s2 >> 27;
    if (count > MAX_SCRATCH - scratch_used) return -1;
    clear(device_table[n], sizeof device_table[n]);
    for (uint32_t i = 0; i < count; i++) {
        uint8_t *page = scratch[scratch_used + i];
        clear(page, PAGE);
        scratch_table[n][i] = to_bus(c, page);
    }
    if (count > 0) device_table[n][0] = to_bus(c, scratch_table[n]);
    write64(operational + DEVICES, to_bus(c, device_table[n]));

    ring_init(c, &c->commands, command_trbs[n]);
    write64(operational + COMMANDS, c->commands.bus | CYCLE);

    clear(events[n], sizeof events[n]);
    c->event_next  = 0;
    c->event_cycle = 1;
    event_table[n][0] = to_bus(c, events[n]);
    event_table[n][1] = to_bus(c, events[n]) >> 32;
    event_table[n][2] = EVENTS;
    event_table[n][3] = 0;
    barrier();
    REG(runtime + EVENT_SIZE) = 1;
    write64(runtime + EVENT_NEXT, to_bus(c, events[n]));
    write64(runtime + EVENT_TABLE, to_bus(c, event_table[n]));

    REG(operational + COMMAND) |= RUN;
    if (wait_for(operational + STATUS, HALTED, 0, 100000) != 0) return -1;

    for (int i = 1; i <= c->ports; i++) {   // power for the ports
        uintptr_t p = operational + PORT(i);
        REG(p) = (REG(p) & PORT_KEEP) | PORT_POWER;
    }
    scratch_used += count;
    controller_count++;
    return 0;
}

int xhci_test(void)
{
    struct controller *c = &controllers[controller_count - 1];
    if (command(c, 0, NO_OPERATION) == 0) return 0;
    xhci_stop(c->base);
    controller_count--;
    return -1;
}

uint32_t xhci_status(uintptr_t base)
{
    return REG(base + (REG(base) & 0xFF) + STATUS);
}

int xhci_ports(void)
{
    int n = 0;
    for (int i = 0; i < controller_count; i++) n += controllers[i].ports;
    return n;
}

static uintptr_t port_register(int port)
{
    struct controller *c = find_port(&port);
    return c->operational + PORT(port);
}

uint32_t xhci_port_state(int port)
{
    return REG(port_register(port));
}

int xhci_connected(int port)
{
    return xhci_port_state(port) & PORT_CONNECTED;
}

int xhci_port_changed(int port)
{
    uintptr_t p = port_register(port);
    uint32_t v = REG(p);
    if (!(v & PORT_PLUGGED)) return 0;
    REG(p) = (v & PORT_KEEP) | PORT_CHANGES;
    return 1;
}

uint32_t xhci_reset_port(int port)
{
    uintptr_t p = port_register(port);
    uint32_t v = REG(p);
    if (!(v & PORT_CONNECTED)) return 0;

    // Ports for USB 3 enable themselves, the others only after a reset
    if (!(v & PORT_ENABLED)) {
        REG(p) = (v & PORT_KEEP) | PORT_CHANGES;
        REG(p) = (REG(p) & PORT_KEEP) | PORT_RESET;
        if (wait_for(p, PORT_RESET_DONE, PORT_RESET_DONE, 500000) != 0)
            return 0;
        wait(20000);                        // recovery time for the device
    }
    v = REG(p);
    REG(p) = (v & PORT_KEEP) | PORT_CHANGES;
    return v & PORT_ENABLED ? v >> 10 & 15 : 0;
}

// ---- Registering devices ----

// A context describes a device to the controller: part 0 is the device itself,
// parts 1 to 31 its endpoints. The input context has one more part in front
// that says what should change
static uint32_t *input_part(const struct controller *c, uint32_t index)
{
    return (uint32_t *)(input + (index + 1) * c->context_size);
}

static uint32_t *current_part(const struct usb_device *d, uint32_t index)
{
    return (uint32_t *)(contexts[d->controller][d->slot]
                        + index * controller_of(d)->context_size);
}

// Prepare the input context with the current data of the device
static void begin_input(const struct usb_device *d, uint32_t change)
{
    clear(input, sizeof input);
    ((uint32_t *)input)[1] = change;
    uint32_t *to = input_part(controller_of(d), 0), *from = current_part(d, 0);
    for (int i = 0; i < 4; i++) to[i] = from[i];
    to[3] = 0;                              // it enters the state itself
}

static int send_input(const struct usb_device *d, uint32_t type)
{
    barrier();
    struct controller *c = controller_of(d);
    return command(c, to_bus(c, input), type | d->slot << 24);
}

// Where the next request goes, in the form the controller wants
static uint64_t ring_position(const struct ring *r)
{
    return (r->bus + r->next * sizeof(struct trb)) | r->cycle;
}

// Describe an endpoint in the input context. type: 2 = bulk out, 4 = control, 6
// = bulk in, 7 = interrupt in
static void describe(const struct controller *c, const struct endpoint *e,
                     uint32_t type, uint32_t max_packet, uint32_t burst)
{
    uint32_t *p = input_part(c, e->index);
    uint64_t start = ring_position(&e->ring);
    p[1] = max_packet << 16 | burst << 8 | type << 3 | 3 << 1;  // 3 attempts
    p[2] = start;
    p[3] = start >> 32;
    p[4] = type == 4 ? 8 : 1024;            // usual length of a request
}

int xhci_add_device(struct usb_device *d)
{
    int port = d->root_port;
    struct controller *c = find_port(&port);
    uint32_t n = c - controllers;
    if (command(c, 0, ENABLE_SLOT) != 0) return -1;
    if (c->answer.slot == 0 || c->answer.slot > MAX_SLOTS) return -1;
    d->controller = n;
    d->slot = c->answer.slot;
    c->devices[d->slot] = d;

    clear(contexts[n][d->slot], sizeof contexts[0][0]);
    device_table[n][d->slot] = to_bus(c, contexts[n][d->slot]);
    d->control.index = 1;
    d->in.index = d->out.index = d->mouse.index = 0;
    ring_init(c, &d->control.ring, rings[n][d->slot][0]);

    clear(input, sizeof input);
    ((uint32_t *)input)[1] = 1u << 0 | 1u << 1;
    uint32_t *p = input_part(c, 0);
    p[0] = 1u << 27 | d->speed << 20 | d->route;
    p[1] = (uint32_t)port << 16;
    p[2] = d->tt_port << 8 | d->tt_slot;
    describe(c, &d->control, 4, d->speed == USB_HIGH  ? 64
                              : d->speed >= USB_SUPER ? 512 : 8, 0);
    if (send_input(d, ADDRESS_DEVICE) == 0) {
        wait(10000);                        // time for the new address
        return 0;
    }
    xhci_remove_device(d);
    return -1;
}

void xhci_remove_device(struct usb_device *d)
{
    if (d->slot == 0) return;
    struct controller *c = controller_of(d);
    command(c, 0, DISABLE_SLOT | d->slot << 24);
    device_table[d->controller][d->slot] = 0;
    c->devices[d->slot] = 0;
    d->slot = 0;
}

int xhci_set_control_size(struct usb_device *d, uint32_t max_packet)
{
    begin_input(d, 1u << 1);
    describe(controller_of(d), &d->control, 4, max_packet, 0);
    return send_input(d, EVALUATE);
}

int xhci_set_hub(struct usb_device *d, uint32_t count, uint32_t think_time)
{
    begin_input(d, 1u << 0);
    uint32_t *p = input_part(controller_of(d), 0);
    p[0] |= 1u << 26;
    p[1] |= count << 24;
    if (d->speed == USB_HIGH) p[2] |= think_time << 16;
    return send_input(d, CONFIGURE);
}

int xhci_add_bulk(struct usb_device *d, struct endpoint *e,
                  uint32_t address, uint32_t max_packet, uint32_t burst)
{
    struct controller *c = controller_of(d);
    int in = address >> 7;
    e->address = address;
    e->index   = (address & 15) * 2 + in;
    ring_init(c, &e->ring, rings[d->controller][d->slot][1 + in]);

    begin_input(d, 1u << 0 | 1u << e->index);
    uint32_t *p = input_part(c, 0);
    if (p[0] >> 27 < e->index)              // number of the last endpoint
        p[0] = (p[0] & 0x07FFFFFF) | e->index << 27;
    describe(c, e, in ? 6 : 2, max_packet, burst);
    if (send_input(d, CONFIGURE) == 0) return 0;
    e->index = 0;
    return -1;
}

int xhci_add_interrupt(struct usb_device *d, struct endpoint *e, uint32_t address,
                       uint32_t max_packet, uint32_t interval)
{
    // The controller counts in 2^n times 125 microseconds. Slow devices give
    // milliseconds, fast ones already n + 1
    uint32_t n = interval > 0 ? interval - 1 : 0;
    if (d->speed == USB_FULL || d->speed == USB_LOW)
        for (n = 3; n < 10 && 2u << n <= interval * 8; n++)
            ;
    if (n > 15) n = 15;

    struct controller *c = controller_of(d);
    e->address = address;
    e->index   = (address & 15) * 2 + 1;
    ring_init(c, &e->ring, rings[d->controller][d->slot][e == &d->mouse ? 3 : 2]);

    begin_input(d, 1u << 0 | 1u << e->index);
    uint32_t *p = input_part(c, 0);
    if (p[0] >> 27 < e->index)
        p[0] = (p[0] & 0x07FFFFFF) | e->index << 27;
    describe(c, e, 7, max_packet, 0);
    p = input_part(c, e->index);
    p[0] = n << 16;
    p[4] = max_packet << 16 | max_packet;
    if (send_input(d, CONFIGURE) == 0) return 0;
    e->index = 0;
    return -1;
}

// ---- Transfers ----

// After an error the endpoint stops. Discard everything old and start again at
// the next free slot in the ring
static void restart(struct usb_device *d, struct endpoint *e, uint32_t type)
{
    uint32_t who = d->slot << 24 | e->index << 16;
    struct controller *c = controller_of(d);
    command(c, 0, type | who);
    command(c, ring_position(&e->ring), SET_POSITION | who);
}

// wait for the request e->last
static int finish(struct usb_device *d, struct endpoint *e, uint32_t n,
                  uint32_t timeout_ms)
{
    ring_bell(controller_of(d), d->slot, e->index);
    uint64_t start = micros();
    while (!e->done) {
        xhci_poll();
        uint64_t us = micros() - start;
        // No need to wait any longer if it was pulled out in the meantime
        if (us > (uint64_t)timeout_ms * 1000
            || (us > 200000 && !xhci_connected(d->root_port))) {
            restart(d, e, STOP_ENDPOINT);
            return USB_ERROR;
        }
    }
    if (e->code == SUCCESS || e->code == SHORT_PACKET)
        return e->left < n ? n - e->left : 0;
    int stalled = e->code == STALLED;
    restart(d, e, RESET_ENDPOINT);
    return stalled ? USB_STALL : USB_ERROR;
}

int xhci_control(struct usb_device *d, uint32_t type, uint32_t request,
                 uint32_t value, uint32_t index, void *data, uint32_t n)
{
    struct endpoint *e = &d->control;
    int in = type >> 7;
    e->last = 0;
    e->done = 0;
    e->left = 0;
    // The 8 bytes of the setup packet are directly in the request
    uint64_t setup = type | request << 8 | value << 16
                     | (uint64_t)(index | n << 16) << 32;
    ring_add(&e->ring, setup, 8, SETUP_STAGE | IMMEDIATE
                                 | (n == 0 ? 0 : in ? 3u << 16 : 2u << 16));
    if (n > 0)
        ring_add(&e->ring, to_bus(controller_of(d), data), n,
                 DATA_STAGE | SHORT_EVENT | (in ? TO_US : 0));
    e->last = ring_add(&e->ring, 0, 0,
                       STATUS_STAGE | REPORT | (in && n > 0 ? 0 : TO_US));
    return finish(d, e, n, 2000);
}

int xhci_bulk(struct usb_device *d, struct endpoint *e, void *data,
              uint32_t n, uint32_t timeout_ms)
{
    e->done = 0;
    e->left = 0;
    e->last = ring_add(&e->ring, to_bus(controller_of(d), data), n,
                       NORMAL | REPORT | SHORT_EVENT);
    return finish(d, e, n, timeout_ms);
}

void xhci_listen(struct usb_device *d, struct endpoint *e, void *buffers,
                 uint32_t count, uint32_t size, uint32_t max_packet)
{
    if (e->failed) restart(d, e, RESET_ENDPOINT);
    e->failed = 0;
    for (uint32_t i = 0; i < count; i++)
        ring_add(&e->ring, to_bus(controller_of(d), buffers) + i * size,
                 max_packet, NORMAL | REPORT | SHORT_EVENT);
    ring_bell(controller_of(d), d->slot, e->index);
}
