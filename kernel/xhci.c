// Retro-DOS
// xhci.c: USB controller following the xHCI standard, without interrupts
//
// We write requests to rings in memory and "ring the doorbell". The controller
// works through them by itself and puts the answers into a ring of their own,
// the event ring. All of this memory is uncached (see mmu.h), so both sides
// always see the same

#include "mmu.h"
#include "timer.h"
#include "xhci.h"

static uintptr_t base, operational, runtime, doorbells;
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

static FOR_DEVICES(PAGE) uint8_t scratch[MAX_SCRATCH][PAGE];
static FOR_DEVICES(PAGE) uint8_t input[PAGE];               // input context
static FOR_DEVICES(2048) uint8_t contexts[MAX_SLOTS + 1][2048];
static FOR_DEVICES(1024) struct trb rings[MAX_SLOTS + 1][3][RING_SIZE];
static FOR_DEVICES(1024) struct trb command_trbs[RING_SIZE];
static FOR_DEVICES(4096) struct trb events[EVENTS];
static FOR_DEVICES(64)   uint64_t device_table[MAX_SLOTS + 1];
static FOR_DEVICES(64)   uint64_t scratch_table[MAX_SCRATCH];
static FOR_DEVICES(64)   uint32_t event_table[4];

static struct ring commands;
static uint32_t    event_next, event_cycle;
static uint32_t    context_size;            // 32 or 64 bytes
static int         ports;

static struct usb_device *devices[MAX_SLOTS + 1];

static struct {
    int      done;
    uint32_t code, slot;
} answer;                                   // for the last command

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

static void ring_init(struct ring *r, struct trb *trbs)
{
    clear(trbs, RING_SIZE * sizeof *trbs);
    r->trbs  = trbs;
    r->next  = 0;
    r->cycle = 1;
}

// Append a request, returns its address
static uint64_t ring_add(struct ring *r, uint64_t address, uint32_t status,
                         uint32_t control)
{
    struct trb *t = &r->trbs[r->next++];
    t->low    = address;
    t->high   = address >> 32;
    t->status = status;
    barrier();
    *(volatile uint32_t *)&t->control = control | r->cycle;

    if (r->next == RING_SIZE - 1) {         // the last slot is the link
        struct trb *l = &r->trbs[r->next];
        l->low    = (uintptr_t)r->trbs;
        l->high   = (uintptr_t)r->trbs >> 32;
        l->status = 0;
        barrier();
        // If another request belongs to it, it goes on without a pause
        *(volatile uint32_t *)&l->control = LINK | TOGGLE | r->cycle
                                            | (control & 1u << 4);
        r->next   = 0;
        r->cycle ^= 1;
    }
    return (uintptr_t)t;
}

static void ring_bell(uint32_t slot, uint32_t target)
{
    barrier();
    REG(doorbells + slot * 4) = target;
}

// ---- Events ----

static void handle_transfer(uint64_t address, uint32_t status,
                            uint32_t control)
{
    uint32_t slot = control >> 24, index = control >> 16 & 31;
    struct usb_device *d = slot <= MAX_SLOTS ? devices[slot] : 0;
    if (!d) return;

    struct endpoint *e = index == d->control.index ? &d->control
                       : index == d->in.index      ? &d->in
                       : index == d->out.index     ? &d->out : 0;
    if (!e) return;
    uint32_t code = status >> 24;
    if (e->report) {
        if (code != SUCCESS && code != SHORT_PACKET) {
            e->failed = 1;
            return;
        }
        // Deliver a packet, then queue the buffer again
        const struct trb *t = (const struct trb *)(uintptr_t)address;
        uint64_t data = t->low | (uint64_t)t->high << 32;
        uint32_t size = t->status;
        e->report(e, (const uint8_t *)(uintptr_t)data,
                  size - (status & 0xFFFFFF));
        ring_add(&e->ring, data, size, NORMAL | REPORT | SHORT_EVENT);
        ring_bell(slot, index);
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
void xhci_poll(void)
{
    int any = 0;
    for (;;) {
        volatile struct trb *t = &events[event_next];
        uint32_t control = t->control;
        if ((control & CYCLE) != event_cycle) break;
        barrier();                          // first bit 0, then the rest
        uint64_t address = t->low | (uint64_t)t->high << 32;

        if (TRB_TYPE(control) == TRANSFER_EVENT) {
            handle_transfer(address, t->status, control);
        } else if (TRB_TYPE(control) == COMMAND_EVENT) {
            answer.code = t->status >> 24;
            answer.slot = control >> 24;
            answer.done = 1;
        }
        any = 1;
        if (++event_next == EVENTS) {
            event_next = 0;
            event_cycle ^= 1;
        }
    }
    if (any)                                // bit 3 acknowledges it
        write64(runtime + EVENT_NEXT, (uintptr_t)&events[event_next] | 1 << 3);
}

// Command to the controller, 0 = OK
static int command(uint64_t address, uint32_t control)
{
    answer.done = 0;
    ring_add(&commands, address, 0, control);
    ring_bell(0, 0);
    uint64_t start = micros();
    while (!answer.done) {
        xhci_poll();
        if (micros() - start > 2000000) return -1;
    }
    return answer.code == SUCCESS ? 0 : -1;
}

// ---- Starting the controller ----

int xhci_init(uintptr_t registers)
{
    base        = registers;
    operational = base + (REG(base) & 0xFF);
    runtime     = base + (REG(base + RUNTIME) & ~31u);
    doorbells   = base + (REG(base + DOORBELLS) & ~3u);
    ports       = REG(base + STRUCTURE1) >> 24;
    context_size = REG(base + CAPABILITY) & 1u << 2 ? 64 : 32;

    REG(operational + COMMAND) &= ~RUN;
    if (wait_for(operational + STATUS, HALTED, HALTED, 100000) != 0) return -1;
    REG(operational + COMMAND) |= RESET;
    if (wait_for(operational + COMMAND, RESET, 0, 1000000) != 0) return -1;
    if (wait_for(operational + STATUS, NOT_READY, 0, 1000000) != 0) return -1;
    if (!(REG(operational + PAGE_SIZE) & 1)) return -1;     // 4 KB

    uint32_t slots = REG(base + STRUCTURE1) & 0xFF;
    REG(operational + CONFIG) = slots < MAX_SLOTS ? slots : MAX_SLOTS;

    // Working memory for it, slot 0 of the device table refers to it
    uint32_t s2 = REG(base + STRUCTURE2);
    uint32_t count = (s2 >> 21 & 31) << 5 | s2 >> 27;
    if (count > MAX_SCRATCH) return -1;
    clear(device_table, sizeof device_table);
    for (uint32_t i = 0; i < count; i++) {
        clear(scratch[i], PAGE);
        scratch_table[i] = (uintptr_t)scratch[i];
    }
    if (count > 0) device_table[0] = (uintptr_t)scratch_table;
    write64(operational + DEVICES, (uintptr_t)device_table);

    ring_init(&commands, command_trbs);
    write64(operational + COMMANDS, (uintptr_t)command_trbs | CYCLE);

    clear(events, sizeof events);
    event_next  = 0;
    event_cycle = 1;
    event_table[0] = (uintptr_t)events;
    event_table[1] = (uint64_t)(uintptr_t)events >> 32;
    event_table[2] = EVENTS;
    event_table[3] = 0;
    barrier();
    REG(runtime + EVENT_SIZE) = 1;
    write64(runtime + EVENT_NEXT, (uintptr_t)events);
    write64(runtime + EVENT_TABLE, (uintptr_t)event_table);

    REG(operational + COMMAND) |= RUN;
    if (wait_for(operational + STATUS, HALTED, 0, 100000) != 0) return -1;

    for (int i = 1; i <= ports; i++) {      // power for the ports
        uintptr_t p = operational + PORT(i);
        REG(p) = (REG(p) & PORT_KEEP) | PORT_POWER;
    }
    return 0;
}

int xhci_ports(void)
{
    return ports;
}

int xhci_connected(int port)
{
    return REG(operational + PORT(port)) & PORT_CONNECTED;
}

int xhci_port_changed(int port)
{
    uintptr_t p = operational + PORT(port);
    uint32_t v = REG(p);
    if (!(v & PORT_PLUGGED)) return 0;
    REG(p) = (v & PORT_KEEP) | PORT_CHANGES;
    return 1;
}

uint32_t xhci_reset_port(int port)
{
    uintptr_t p = operational + PORT(port);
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
static uint32_t *input_part(uint32_t index)
{
    return (uint32_t *)(input + (index + 1) * context_size);
}

static uint32_t *current_part(const struct usb_device *d, uint32_t index)
{
    return (uint32_t *)(contexts[d->slot] + index * context_size);
}

// Prepare the input context with the current data of the device
static void begin_input(const struct usb_device *d, uint32_t change)
{
    clear(input, sizeof input);
    ((uint32_t *)input)[1] = change;
    uint32_t *to = input_part(0), *from = current_part(d, 0);
    for (int i = 0; i < 4; i++) to[i] = from[i];
    to[3] = 0;                              // it enters the state itself
}

static int send_input(const struct usb_device *d, uint32_t type)
{
    barrier();
    return command((uintptr_t)input, type | d->slot << 24);
}

// Describe an endpoint in the input context. type: 2 = bulk out, 4 = control, 6
// = bulk in, 7 = interrupt in
static void describe(const struct endpoint *e, uint32_t type,
                     uint32_t max_packet, uint32_t burst)
{
    uint32_t *p = input_part(e->index);
    uint64_t start = (uintptr_t)&e->ring.trbs[e->ring.next] | e->ring.cycle;
    p[1] = max_packet << 16 | burst << 8 | type << 3 | 3 << 1;  // 3 attempts
    p[2] = start;
    p[3] = start >> 32;
    p[4] = type == 4 ? 8 : 1024;            // usual length of a request
}

int xhci_add_device(struct usb_device *d)
{
    if (command(0, ENABLE_SLOT) != 0) return -1;
    if (answer.slot == 0 || answer.slot > MAX_SLOTS) return -1;
    d->slot = answer.slot;
    devices[d->slot] = d;

    clear(contexts[d->slot], sizeof contexts[0]);
    device_table[d->slot] = (uintptr_t)contexts[d->slot];
    d->control.index = 1;
    d->in.index = d->out.index = 0;
    ring_init(&d->control.ring, rings[d->slot][0]);

    clear(input, sizeof input);
    ((uint32_t *)input)[1] = 1u << 0 | 1u << 1;
    uint32_t *p = input_part(0);
    p[0] = 1u << 27 | d->speed << 20 | d->route;
    p[1] = d->root_port << 16;
    p[2] = d->tt_port << 8 | d->tt_slot;
    describe(&d->control, 4, d->speed == USB_HIGH  ? 64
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
    command(0, DISABLE_SLOT | d->slot << 24);
    device_table[d->slot] = 0;
    devices[d->slot] = 0;
    d->slot = 0;
}

int xhci_set_control_size(struct usb_device *d, uint32_t max_packet)
{
    begin_input(d, 1u << 1);
    describe(&d->control, 4, max_packet, 0);
    return send_input(d, EVALUATE);
}

int xhci_set_hub(struct usb_device *d, uint32_t count, uint32_t think_time)
{
    begin_input(d, 1u << 0);
    uint32_t *p = input_part(0);
    p[0] |= 1u << 26;
    p[1] |= count << 24;
    if (d->speed == USB_HIGH) p[2] |= think_time << 16;
    return send_input(d, CONFIGURE);
}

int xhci_add_bulk(struct usb_device *d, struct endpoint *e,
                  uint32_t address, uint32_t max_packet, uint32_t burst)
{
    int in = address >> 7;
    e->address = address;
    e->index   = (address & 15) * 2 + in;
    ring_init(&e->ring, rings[d->slot][1 + in]);

    begin_input(d, 1u << 0 | 1u << e->index);
    uint32_t *p = input_part(0);
    if (p[0] >> 27 < e->index)              // number of the last endpoint
        p[0] = (p[0] & 0x07FFFFFF) | e->index << 27;
    describe(e, in ? 6 : 2, max_packet, burst);
    if (send_input(d, CONFIGURE) == 0) return 0;
    e->index = 0;
    return -1;
}

int xhci_add_interrupt(struct usb_device *d, uint32_t address,
                       uint32_t max_packet, uint32_t interval)
{
    // The controller counts in 2^n times 125 microseconds. Slow devices give
    // milliseconds, fast ones already n + 1
    uint32_t n = interval > 0 ? interval - 1 : 0;
    if (d->speed == USB_FULL || d->speed == USB_LOW)
        for (n = 3; n < 10 && 2u << n <= interval * 8; n++)
            ;
    if (n > 15) n = 15;

    struct endpoint *e = &d->in;
    e->address = address;
    e->index   = (address & 15) * 2 + 1;
    ring_init(&e->ring, rings[d->slot][2]);

    begin_input(d, 1u << 0 | 1u << e->index);
    uint32_t *p = input_part(0);
    if (p[0] >> 27 < e->index)
        p[0] = (p[0] & 0x07FFFFFF) | e->index << 27;
    describe(e, 7, max_packet, 0);
    p = input_part(e->index);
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
    command(0, type | who);
    command((uintptr_t)&e->ring.trbs[e->ring.next] | e->ring.cycle,
            SET_POSITION | who);
}

// wait for the request e->last
static int finish(struct usb_device *d, struct endpoint *e, uint32_t n,
                  uint32_t timeout_ms)
{
    ring_bell(d->slot, e->index);
    uint64_t start = micros();
    while (!e->done) {
        xhci_poll();
        if (micros() - start > (uint64_t)timeout_ms * 1000) {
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
        ring_add(&e->ring, (uintptr_t)data, n,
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
    e->last = ring_add(&e->ring, (uintptr_t)data, n,
                       NORMAL | REPORT | SHORT_EVENT);
    return finish(d, e, n, timeout_ms);
}

void xhci_listen(struct usb_device *d, struct endpoint *e, void *buffers,
                 uint32_t count, uint32_t size, uint32_t max_packet)
{
    if (e->failed) restart(d, e, RESET_ENDPOINT);
    e->failed = 0;
    for (uint32_t i = 0; i < count; i++)
        ring_add(&e->ring, (uintptr_t)buffers + i * size, max_packet,
                 NORMAL | REPORT | SHORT_EVENT);
    ring_bell(d->slot, e->index);
}
