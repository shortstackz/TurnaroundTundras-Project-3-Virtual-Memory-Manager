/*
 * CS3600 - Virtual Memory Manager 
 * Physical memory: 64 frames; TLB: 16 entries
 * TLB replacement: FIFO; physical page replacement: LRU
 *
 * Team Name: TurnaroundTundras
 *
 * Complete the TODO functions. This starter intentionally does not
 * implement address translation or replacement algorithms.
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#define PAGE_SIZE 256
#define NUM_PAGES 256
#define NUM_FRAMES 64
#define TLB_SIZE 16
#define PHYSICAL_MEMORY_SIZE (NUM_FRAMES * PAGE_SIZE)

typedef struct {
    int frame_number;
    int valid;
} PageTableEntry;

typedef struct {
    int page_number;
    int frame_number;
    int valid;
    unsigned long long insertion_order; /* For FIFO among valid entries */
} TLBEntry;

static PageTableEntry page_table[NUM_PAGES];
static TLBEntry tlb[TLB_SIZE];
static int8_t physical_memory[PHYSICAL_MEMORY_SIZE];
static int frame_to_page[NUM_FRAMES]; /* -1 means unused */

/* LRU: update last_access[page] on EVERY reference, even a TLB hit. */
static unsigned long long last_access[NUM_PAGES];
static unsigned long long access_clock = 0;

/* TLB FIFO: insertion order, not most recent lookup. */
static unsigned long long tlb_insertion_clock = 0;
static int next_free_frame = 0;

static unsigned long long total_addresses = 0;
static unsigned long long page_faults = 0;
static unsigned long long tlb_hits = 0;
static FILE *backing_store = NULL;

static void initialize_memory(void);
static int get_page_number(int logical_address);
static int get_offset(int logical_address);
static int search_tlb(int page_number);
static void update_tlb(int page_number, int frame_number);
static void invalidate_tlb(int page_number);
static int search_page_table(int page_number);
static void load_page(int page_number, int frame_number);
static void update_lru(int page_number);
static int lru_page_replacement(void);
static int handle_page_fault(int page_number);
static int translate_address(int logical_address);
static void print_statistics(void);

static void initialize_memory(void)
{
    /* TODO: Initialize all page-table entries, TLB entries,
     * frame_to_page, last_access, clocks, and counters.
     */
    /* DONE TODO!
    */
    for (int i = 0; i < NUM_PAGES; i++) {
        page_table[i].frame_number = -1;
        page_table[i].valid = 0;
        last_access[i] = 0;
    }

    for (int i = 0; i < TLB_SIZE; i++) {
        tlb[i].page_number = -1;
        tlb[i].frame_number = -1;
        tlb[i].valid = 0;
        tlb[i].insertion_order = 0;
    }

    for (int i = 0; i < NUM_FRAMES; i++) {
        frame_to_page[i] = -1;
    }

    memset(physical_memory, 0, sizeof(physical_memory));

    access_clock = 0;
    tlb_insertion_clock = 0;
    next_free_frame = 0;

    total_addresses = 0;
    page_faults = 0;
    tlb_hits = 0;
}

static int get_page_number(int logical_address)
{
    /* TODO: Extract the upper eight bits. */
    /* DONE TODO!
    */
    return (logical_address >> 8) & 0xFF;
}

static int get_offset(int logical_address)
{
    /* TODO: Extract the lower eight bits. */
    /* DONE TODO!
    */
    return logical_address & 0xFF;
}

static int search_tlb(int page_number)
{
    /* TODO: Return the frame on a valid hit; otherwise -1.
     * Do NOT change FIFO insertion order on a hit.
     * DONE TODO!
     */
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].valid && tlb[i].page_number == page_number) {
            /* Update insertion order only on hit 
            * so ht doesn't affect FIFO */
            return tlb[i].frame_number;
        }
    }
    return -1;
}

static void update_tlb(int page_number, int frame_number)
{
    /* TODO: Avoid duplicate valid entries. Reuse invalid slots.
     * If full, replace the valid entry with the oldest
     * insertion_order. Update insertion order only on insertion.
     * DONE TODO!
     */
    int target = -1;

    /* Check if page is valid, keep it (no duplicate) and leave FIFO unchanged*/
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].valid && tlb[i].page_number == page_number) {
            tlb[i].frame_number = frame_number;
            return;
        }
    }

    for (int i = 0; i < TLB_SIZE; i++) {
        if (!tlb[i].valid) {
            target = i;
            break;
        }
    }

    /* Reuse invalid/empty slots if available */
    if (target == -1) {
        target = 0;
        for (int i = 1; i < TLB_SIZE; i++) {
            if (tlb[i].insertion_order < tlb[target].insertion_order) {
                target = i;
            }
        }
    }
    /* TLB full: FIFO - replace valid entry inserted earliest */
    tlb[target].page_number = page_number;
    tlb[target].frame_number = frame_number;
    tlb[target].valid = 1;
    tlb[target].insertion_order = ++tlb_insertion_clock;
}

static void invalidate_tlb(int page_number)
{
    /* TODO: Invalidate ALL entries mapping the evicted page. 
    * DONE TODO! 
    */
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].valid && tlb[i].page_number == page_number) {
            tlb[i].valid = 0;
        }
    }
}

static int search_page_table(int page_number)
{
    /* TODO: Return resident frame, or -1 if page is absent. */
    if (page_table[page_number].valid) {
        return page_table[page_number].frame_number;
    }
    return -1;
}

static void load_page(int page_number, int frame_number)
{
    // TODO: DONE
    if (fseek(backing_store, (long)page_number * PAGE_SIZE, SEEK_SET) != 0) {
        perror("Failed to load page in backing store");
        exit(EXIT_FAILURE);
    }

    if(fread(&physical_memory[frame_number * PAGE_SIZE], 1, PAGE_SIZE, backing_store) != PAGE_SIZE){
        fprintf(stderr, "Failed reading page %d from backing store\n", page_number);
        exit(EXIT_FAILURE);
    }
}

static void update_lru(int page_number)
{
    // TODO: DONE
    last_access[page_number] = ++access_clock; 
}

static int lru_page_replacement(void)
{
    // TODO: DONE
    int lru_frame = -1;
    int lru_page = -1;

    for(int f = 0; f < NUM_FRAMES; f++){
        int page = frame_to_page[f];
        if(page != -1 && page_table[page].valid){
            if(lru_frame == -1 || last_access[page] < last_access[lru_page]){
                lru_frame = f;
                lru_page = page;
            }
        }
    }

    page_table[lru_page].valid = 0;
    page_table[lru_page].frame_number = -1;
    invalidate_tlb(lru_page);
    frame_to_page[lru_frame] = -1;

    return lru_frame;
}

static int handle_page_fault(int page_number)
{
    // TODO: DONE
    int frame;
    page_faults++;

    if (next_free_frame < NUM_FRAMES) {
        frame = next_free_frame++;
    }
    else {
        frame = lru_page_replacement();
    }

    load_page(page_number, frame);
    
    page_table[page_number].frame_number = frame;
    page_table[page_number].valid = 1;
    frame_to_page[frame] = page_number;
    return frame;
}

static int translate_address(int logical_address)
{
    // TODO: DONE
    int page_number = get_page_number(logical_address);
    int offset = get_offset(logical_address);
    int frame_number = search_tlb(page_number);

    if (frame_number != -1) {
        tlb_hits++;
    } 
    else {
        frame_number = search_page_table(page_number);
        if (frame_number == -1) {
            frame_number = handle_page_fault(page_number);
        }  
        update_tlb(page_number, frame_number);
    }
    
    update_lru(page_number);
    
    int physical_address = (frame_number * PAGE_SIZE) + offset;
    int8_t value = physical_memory[physical_address];
    printf("Logical Address: %d, Physical Address: %d, Value: %d\n",
        logical_address, physical_address, value);
    return physical_address;
}

static void print_statistics(void)
{
    // TODO: DONE
    double page_fault_rate = 0.0;
    double tlb_hit_rate = 0.0;
    if (total_addresses > 0) {
        page_fault_rate = ((double)page_faults / total_addresses) * 100.0;
        tlb_hit_rate = ((double)tlb_hits / total_addresses) * 100.0;
    }
    
    printf("\n========== Performance Statistics ==========\n\n");
    printf("Total Addresses: %llu\n", total_addresses);
    printf("Page Faults: %llu\n", page_faults);
    printf("Page Fault Rate: %.2f%%\n", page_fault_rate); 
    printf("TLB Hits: %llu\n", tlb_hits);
    printf("TLB Hit Rate: %.2f%%\n", tlb_hit_rate);
    printf("\n============================================\n");
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s BACKING_STORE.bin addresses.txt\n", argv[0]);
        return EXIT_FAILURE;
    }

    backing_store = fopen(argv[1], "rb");
    if (backing_store == NULL) {
        perror("Error opening backing store");
        return EXIT_FAILURE;
    }

    FILE *address_file = fopen(argv[2], "r");
    if (address_file == NULL) {
        perror("Error opening address file");
        fclose(backing_store);
        return EXIT_FAILURE;
    }

    initialize_memory();
    int logical_address;
    while (fscanf(address_file, "%d", &logical_address) == 1) {
        if (logical_address < 0 || logical_address > 65535) {
            fprintf(stderr, "Invalid logical address: %d\n", logical_address);
            fclose(address_file);
            fclose(backing_store);
            return EXIT_FAILURE;
        }
        total_addresses++;
        translate_address(logical_address);
    }

    if (ferror(address_file)) {
        perror("Error reading address file");
        fclose(address_file);
        fclose(backing_store);
        return EXIT_FAILURE;
    }

    print_statistics();
    fclose(address_file);
    fclose(backing_store);
    return EXIT_SUCCESS;
}
