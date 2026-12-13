/* =======================================================================
   Following along with cassy Muratori performance awareness programming course,
   a header lib for helper functions.
    ======================================================================== */
#ifndef PERFORMACE_AWARE_PROGRAMMING_HELPER_H
#define PERFORMACE_AWARE_PROGRAMMING_HELPER_H


#ifdef DEBUG
#define DEBUG_PRINT(print) \
    do { \
        fprintf(stderr, "[DEBUG] %s:%d:%s(): ", __FILE__, __LINE__, __func__); \
        (print); \
    } while(0);
#else
#define DEBUG_PRINT(print)
#endif

#include <sys/mman.h>
#define REQUEST_MEMORY(size) mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0)
#define FREE_MEMORY(ptr, size) munmap(ptr, size)

#define array_count(arr) (sizeof(arr) / sizeof(arr[0]))

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <math.h>
#include <sys/time.h>
#include <x86intrin.h>
#include <assert.h>
#include <sys/resource.h>

/* ========================================================================
    Haversine Calculation
    ======================================================================== */
double calculate_haversine(double* points, uint64_t count);

/* ========================================================================
    Pointer Deconstruction
    ======================================================================== */

typedef struct
{
    uint16_t PML4_table;
    uint16_t page_directory_pointer_table;
    uint16_t page_directory;
    uint16_t page_table;
    uint32_t offset;
    uint8_t page_type;
} Deconstructed_Pointer;

enum : uint8_t
{
    NORMAL_4K,
    BIG_2MB,
    BIG_1GB,
};


#define LEVEL_BITMASK 0x1FF
Deconstructed_Pointer deconst_ptr(void* ptr);
Deconstructed_Pointer deconst_ptr_2MB(void* ptr);
Deconstructed_Pointer deconst_ptr_1GB(void* ptr);
void print_pointer_info(void* ptr, uint8_t page_type);
void _print_pointer_info(Deconstructed_Pointer ptr);

/* ========================================================================
    Page Faults
    ======================================================================== */

static inline uint64_t get_page_faults()
{
    struct rusage info;
    getrusage(RUSAGE_SELF, &info);
    if (info.ru_majflt > 0)
        printf("include in page_faults is %lu major fault\n", info.ru_majflt);
    return (uint64_t)info.ru_minflt + info.ru_majflt;
}

/* ========================================================================
    Arena Memory Allocator
    ======================================================================== */
#define ARENA_BLOCK_SIZE  (1024 * 1024)   //size of block currently 1MB

/* Dynamic size Arena Block Allocation */ //if over the default size will make a block for that size
typedef struct Arena_Block
{
    uint8_t* memory;            //raw memory -> 1 per byte
    size_t size;                //total block size
    size_t used;                //how much of the block is used
    struct Arena_Block* next;   //link to next block if we need more space
} Arena_Block;

/* Arena Structure */
typedef struct
{
    Arena_Block* current;       //currently allocating block
    Arena_Block* first;         //start of our block
    size_t total_allocated;     //Total byte allocated
    size_t defualt_block_size;  // size of new block
    size_t alignment;           //number of bits the Arena should be aligned to
} Arena;
/* Initaialize the arena with a default block size and alignment, returns NULL if failed to initialize */
Arena* arena_init(size_t defualt_block_size, size_t alignment);
/* Destroy the arena and FREE_MEMORY all associated memory */
void arena_destroy(Arena* arena);
/* Allocates memory from the arena. Returns NULL if allocation fails. The out_size_alloc sends back total allocated space, can be NULL if not needed.*/
void* arena_alloc(Arena* arena, size_t size, size_t* out_size_alloc);
void arena_reset(Arena* arena); //just restting all the allocated counters to zero and ptr to the start for the blocks
//to realloc, old_size is needed to add back to FREE_MEMORY list properly
void* arena_realloc(Arena* arena, void* old_ptr, size_t new_size, size_t* out_size_alloc);


#define LINE_P 0
#define NEWLINE_P 1
void print_binary_32(const uint32_t var_32, uint8_t new_line);
void print_binary_16(const uint16_t var_16, uint8_t new_line);
void print_binary_8(const uint8_t var_8, uint8_t new_line);


/* ========================================================================
    String
    ======================================================================== */

typedef struct
{
    uint64_t count;
    uint8_t* data;
} String;

#define STR(literal) (String){sizeof(literal) -1, (uint8_t*)(literal)}
#define STRLEN(String) (String->count)

static inline bool are_equal(String* a, String* b);
static inline bool in_bounds(String* a, uint64_t index);
static inline void string_print(String* string);
static inline void string_println(String* string);
static inline String* string_init(uint64_t count, Arena* arena);
//assumes REQUEST_MEMORY creation
static inline void string_destroy(String* string);
static String* read_entire_file(char* file_name, Arena* arena);


/* ========================================================================
    Harness
    ======================================================================== */

#define OS_TIMER_FREQ (uint64_t)1000000

typedef struct
{
    uint64_t start, end;
    uint64_t min, max, total, count;
    uint64_t data;
    String label;
} Ref_Block;

#define MAX_TIME_STAMPS 50
typedef struct Harness
{
    uint64_t start, end;
    uint64_t data;
    Ref_Block block[MAX_TIME_STAMPS];
    String function_label;
    uint32_t recursive_calls;
    uint8_t block_index;
} Harness;

#define MAX_HARNESS 100
typedef struct
{
    uint64_t start, end;
    Harness harness[MAX_HARNESS];
    uint8_t harness_index;
} Profiler;

typedef struct
{
    uint64_t start;
    Ref_Block* block;
} Ref_Data_Block;

static inline void profiler_start(Profiler* p);
static inline void profiler_end(Profiler* p);
static inline void ref_block_end(Ref_Data_Block stamp);
static inline Ref_Block* ref_block_init(Harness* harness, String label, const uint64_t data_through, const uint64_t start);
static inline Ref_Data_Block ref_block_start(Profiler* profiler, String harness, String label, const uint64_t data_through);
static inline void harness_end(Harness* harness);
static inline Harness* harness_start(Profiler* p, String function_name, const uint64_t data_through);
static void print_profiling_stats(Profiler* p);
static inline void basic_program_runtime(Ref_Block* block);

static inline uint64_t os_timer();
static inline uint64_t get_rdtsc();
static inline uint64_t test_rdtsc_frequency(uint32_t milli_sec);

#ifdef PROFILER
#define TIME_FUNCTION Harness* function_harness = harness_start(&global_profiler, STR(__func__), 0)
#define TIME_FUNCTION_END harness_end(function_harness)
#define TIME_BLOCK(label) Ref_Data_Block block##label = ref_block_start(&global_profiler, STR(__func__), STR(#label), 0)
#define TIME_BLOCK_END(label) ref_block_end(block##label)

#define HARNESS_BEGIN(label, size) Harness* harness##label = harness_start(&global_profiler, STR(#label), size)
#define HARNESS_END(label) harness_end(harness##label)
#define HARNESS_BLOCK(harness, label, size) Ref_Data_Block block##label = ref_block_start(&global_profiler, STR(#harness), STR(#label), size)
#define HARNESS_BLOCK_END(label) ref_block_end(block##label)

#define PROFILER_START profiler_start(&global_profiler)
#define PROFILER_END profiler_end(&global_profiler)
#define PROFILER_PRINT print_profiling_stats(&global_profiler)

static Profiler global_profiler;
#elif defined RUNTIME
#define PROFILER_START Ref_Block program_runtime = {get_rdtsc()};
#define PROFILER_END program_runtime.end = get_rdtsc();
#define PROFILER_PRINT basic_program_runtime(&program_runtime);
#define TIME_FUNCTION
#define TIME_FUNCTION_END
#define HARNESS_BEGIN(label, size)
#define HARNESS_END(label)
#define HARNESS_BLOCK(harness, label, size)
#define HARNESS_BLOCK_END(label)
#define TIME_BLOCK(label)
#define TIME_BLOCK_END(label)
#else
#define PROFILER_START
#define PROFILER_END
#define PROFILER_PRINT
#define TIME_FUNCTION
#define TIME_FUNCTION_END
#define HARNESS_BEGIN(label, size)
#define HARNESS_END(label)
#define HARNESS_BLOCK(harness, label, size)
#define HARNESS_BLOCK_END(label)
#define TIME_BLOCK(label)
#define TIME_BLOCK_END(label)
#endif





//#endif // PERFORMACE_AWARE_PROGRAMMING_HELPER_H
//#ifdef PERFORMACE_AWARE_PROGRAMMING_HELPER_IMPLEMENTATION
#define COLOR_RESET   "\033[0m"

#define COLOR_BLACK   "\033[0;30m"
#define COLOR_RED     "\033[0;31m"
#define COLOR_GREEN   "\033[0;32m"
#define COLOR_YELLOW  "\033[0;33m"
#define COLOR_BLUE    "\033[0;34m"
#define COLOR_MAGENTA "\033[0;35m"
#define COLOR_CYAN    "\033[0;36m"
#define COLOR_WHITE   "\033[0;37m"

#define COLOR_BOLD_BLACK   "\033[1;30m"
#define COLOR_BOLD_RED     "\033[1;31m"
#define COLOR_BOLD_GREEN   "\033[1;32m"
#define COLOR_BOLD_YELLOW  "\033[1;33m"
#define COLOR_BOLD_BLUE    "\033[1;34m"
#define COLOR_BOLD_MAGENTA "\033[1;35m"
#define COLOR_BOLD_CYAN    "\033[1;36m"
#define COLOR_BOLD_WHITE   "\033[1;37m"

typedef enum
{
    MB,
    GB
} Memory_Converstion;

static inline float bytes_to(const uint64_t bytes, Memory_Converstion to)
{
    switch (to)
    {
    case MB:
        return (float)bytes / (1024*1024);
    case GB:
        return (float)bytes / (1024*1024*1024);
    }
}

static inline void profiler_start(Profiler* p)
{
    memset(p, 0, sizeof(Profiler));
    p->start = get_rdtsc();
}

static inline void profiler_end(Profiler* p)
{
    p->end = get_rdtsc();
}

static inline Harness* harness_start(Profiler* p, String function_name, const uint64_t data_through)
{
    assert((p->harness_index < MAX_HARNESS -1 || p->harness[p->harness_index -1].end == 0)  && "ERROR - max amount of Harnesses have placed");
    if (p->harness[p->harness_index -1].end == 0 && p->harness[p->harness_index -1].start > 0 && p->harness_index > 0)
    {
        ++p->harness[p->harness_index -1].recursive_calls;
        return NULL;
    }
    Harness* h        = &p->harness[p->harness_index++];
    h->function_label = function_name;
    h->data           = data_through;
    h->start          = get_rdtsc();

    return h;
}

static inline void harness_end(Harness* harness)
{
    if (harness == NULL)
        return;
    harness->end = get_rdtsc();
}

static inline bool find_harness(Profiler* p, String label, uint8_t* k)
{
    for (int j = p->harness_index -1; j >= 0; --j)
    {
        if (are_equal(&p->harness[j].function_label, &label))
        {
            *k = j;
            return true;
        }
    }
    return false;
}

static inline bool find_ref_block(Harness* h, String label, uint8_t* index)
{
    for (int j = h->block_index -1; j >= 0; --j)
    {
        if (are_equal(&h->block[j].label, &label))
        {
            *index = j;
            return true;
        }
    }
    return false;
}

static inline Ref_Block* ref_block_init(Harness* harness, String label, const uint64_t data_through, const uint64_t start)
{
    if (harness == NULL)
        return NULL;
    else if (harness->block_index >= MAX_TIME_STAMPS)
    {
        printf(COLOR_BOLD_CYAN " WARNING - harness: ");
        string_print(&harness->function_label);
        printf(COLOR_RESET " has already had maximum ref_blocks taken\n");
        return NULL;
    }

    Ref_Block* block = &harness->block[harness->block_index++];
    block->label     = label;
    block->data      = data_through;
    block->start     = start ? start : get_rdtsc();

    return block;
}

static inline Ref_Data_Block ref_block_start(Profiler* profiler, String harness, String label, const uint64_t data_through)
{
    Ref_Data_Block b = {0};
    uint8_t index;
    if (!find_harness(profiler, harness, &index))
    {
        printf(COLOR_BOLD_MAGENTA "WARNING - harness: `");
        string_print(&harness);
        printf(COLOR_RESET "` Initaialised yet / not found\n");
        return b;
    }
    Harness* h = &profiler->harness[index];
    if (find_ref_block(h, label, &index))
    {
        b.start = get_rdtsc();
        b.block = &h->block[index];
    }
    else
    {
        b.start = get_rdtsc();
        b.block = ref_block_init(h, label, data_through, b.start);
    }

    return b;
}

static inline void ref_block_end(Ref_Data_Block stamp)
{
    if (!stamp.block)
        return;

    uint64_t ticks = get_rdtsc();
    Ref_Block* b   = stamp.block;

    if (b->start == stamp.start)
    {
        b->end = ticks;
        ticks -= stamp.start;
        b->min = b->max = ticks;

    }
    else
        ticks -= stamp.start;


    if (ticks < b->min)
        b->min = ticks;
    else if (ticks > b->max)
        b->max = ticks;

    b->total += ticks;
    ++b->count;
}

static inline void basic_program_runtime(Ref_Block* block)
{
    const uint64_t rdtsc_freq_est = test_rdtsc_frequency(500);
    const uint64_t total_rdtsc    = block->end - block->start;
    printf("\n\t================================== Runtime =====================================\n");
    printf("\trdtsc freq: %lu *times are estimated based on rdtsc frequency calculation\n", rdtsc_freq_est);
    printf("\tprogram start: %lu -> end %lu\n\tprogram total: %lu, 100%% %0.4fsec\n", block->start, block->end, total_rdtsc, (float)total_rdtsc / rdtsc_freq_est);
}

static void print_block_stats(const uint64_t rdtsc_freq_est, Ref_Block* block, const uint64_t total_rdtsc, const uint64_t function_rdtsc, const uint32_t recursive)
{

    printf("\t\tblock ");
    string_print(&block->label);
    if (block->count > 1)
    {
        printf(": %lu min, %lu max, %lu count, %lu avg (rdtsc ticks)\n", block->min, block->max, block->count, block->total / block->count);
        printf("\t\tblock total: %lu, %0.2f%% (func.), %0.2f%% (total), %0.4fsec", block->total, 100*((float)block->total/function_rdtsc), 100*((float)block->total/total_rdtsc), (float)block->total/rdtsc_freq_est);
        if (block->data)
            printf(", %0.2fmb - %0.2fgb/s", bytes_to(block->data, MB), bytes_to(block->data, GB)/((float)((float)block->total / block->count)/rdtsc_freq_est));
    }
    else
    {
        const uint64_t block_total = block->end - block->start;
        printf(" start: %lu -> end %lu\n\t\tblock total: %lu, %0.2f%% (func.), %0.2f%% (total), %0.4fsec", block->start, block->end, block_total, 100*((float)block_total/function_rdtsc), 100*((float)block_total/total_rdtsc), (float)block_total/rdtsc_freq_est);
        if (block->data)
            printf(", %0.2fmb - %0.2fgb/s", bytes_to(block->data, MB), bytes_to(block->data, GB)/((float)block_total/rdtsc_freq_est));
    }
    printf("\n");
}

static void print_harness_stats(const uint64_t rdtsc_freq_est, Harness* h, const uint64_t total_rdtsc)
{
    const bool recursive          = h->recursive_calls != 0;
    const uint64_t function_rdtsc = h->end - h->start;

    printf("\tfunc. ");
    string_print(&h->function_label);
    if (recursive)
        printf("[%u]", h->recursive_calls +1);
    printf(": start %lu -> end %lu\n\tfunc. total: %lu, %0.2f%%, %0.4fsec", h->start, h->end, function_rdtsc, 100*((float)function_rdtsc/total_rdtsc), (float)function_rdtsc / rdtsc_freq_est);
    if (h->data)
        printf(", %0.2fmb - %0.2fgb/s", bytes_to(h->data, MB), bytes_to(h->data, GB)/((float)function_rdtsc/rdtsc_freq_est));
    printf("\n");
    for(uint8_t i = 0; i < h->block_index; ++i)
        print_block_stats(rdtsc_freq_est, &h->block[i], total_rdtsc, function_rdtsc, h->recursive_calls);
}

static void print_quick_summary(const uint64_t rdtsc_freq_est, Profiler* p, const uint64_t total_rdtsc)
{
    printf("\n\t================================== Summary =====================================\n");
    for (uint8_t i = 0; i < p->harness_index; ++i)
    {
        Harness* h                    = &p->harness[i];
        const uint64_t function_rdtsc = h->end - h->start;
        const uint32_t recursive      = h->recursive_calls;

        printf("\tfunc. ");
        string_print(&h->function_label);
        if (recursive)
            printf("[%u]", h->recursive_calls +1);
        printf(": %lu, %0.2f%%, %0.4fsec", function_rdtsc, 100*((float)function_rdtsc/total_rdtsc), (float)function_rdtsc / rdtsc_freq_est);
        if (h->data)
            printf(", %0.2fmb - %0.2fgb/s", bytes_to(h->data, MB), bytes_to(h->data, GB)/((float)function_rdtsc/rdtsc_freq_est));
        printf("\n");

        for (uint8_t k = 0; k < h->block_index; ++k)
        {
            Ref_Block* block = &h->block[k];
            printf("\t\tblock ");
            string_print(&block->label);
            if (block->count > 1)
            {
                printf(": %lu, %lu avg, %0.2f%% (func.), %0.2f%% (total), %0.4fsec", block->total, block->total / block->count, 100*((float)block->total/function_rdtsc), 100*((float)block->total/total_rdtsc), (float)block->total/rdtsc_freq_est);
                if (block->data)
                    printf(", %0.2fmb - %0.2fgb/s", bytes_to(block->data, MB), bytes_to(block->data, GB)/((float)((float)block->total / block->count)/rdtsc_freq_est));
            }
            else
            {
                const uint64_t block_total = block->end - block->start;
                printf(": %lu, %0.2f%% (func.), %0.2f%% (total), %0.4fsec", block_total, 100*((float)block_total/function_rdtsc), 100*((float)block_total/total_rdtsc), (float)block_total/rdtsc_freq_est);
                if (block->data)
                    printf(", %0.2fmb - %0.2fgb/s", bytes_to(block->data, MB), bytes_to(block->data, GB)/((float)block_total/rdtsc_freq_est));
            }
            printf("\n");
        }
    }
    printf("\n\ttotal: %lu, 100%% %0.4fsec\n",total_rdtsc, (float)total_rdtsc / rdtsc_freq_est);

}

static void print_profiling_stats(Profiler* p)
{
    const uint64_t rdtsc_freq_est = test_rdtsc_frequency(500);
    printf("\n\t================================== Profiler ====================================\n");
    printf("\trdtsc freq: %lu *times are estimated based on rdtsc frequency calculation\n", rdtsc_freq_est);
    const uint64_t total_rdtsc = p->end - p->start;
    printf("\tprogram start: %lu -> end %lu\n\tprogram total: %lu, 100%% %0.4fsec\n", p->start, p->end, total_rdtsc, (float)total_rdtsc / rdtsc_freq_est);
    for (uint8_t i = 0; i < p->harness_index; ++i)
    {
        printf("\n");
        print_harness_stats(rdtsc_freq_est, &p->harness[i], total_rdtsc);
    }
    print_quick_summary(rdtsc_freq_est, p, total_rdtsc);
}

static inline uint64_t os_timer()
{
    struct timeval Value;
    gettimeofday(&Value, 0);

    return (OS_TIMER_FREQ*(uint64_t)Value.tv_sec) + (uint64_t)Value.tv_usec;
}
static inline uint64_t get_rdtsc()
{
    return __rdtsc();
}

static uint64_t test_rdtsc_frequency(uint32_t milli_sec)
{
    uint64_t waiting_time = milli_sec * (OS_TIMER_FREQ / 1000);


    uint64_t os_start = os_timer();
    uint64_t rdtsc_start = get_rdtsc();
    uint64_t os_end = 0;
    uint64_t os_elapsed = 0;
    while(os_elapsed < waiting_time)
    {
        os_end = os_timer();
        os_elapsed = os_end - os_start;
    }

    uint64_t rdtsc_end = get_rdtsc();

    uint64_t rdtsc_freq;
    if(os_elapsed)
    {
        rdtsc_freq = OS_TIMER_FREQ * (rdtsc_end - rdtsc_start) / os_elapsed;
    }
    return rdtsc_freq;
}


// Arena memory implementation
static Arena_Block* arena_add_block(Arena *arena, size_t minimumSize)
{
    //checking if size fits in one block
    size_t block_size = minimumSize > arena->defualt_block_size ? minimumSize : arena->defualt_block_size;

    // allocate block struct
    Arena_Block* block = (Arena_Block*)REQUEST_MEMORY(sizeof(Arena_Block));
    if(!block)
    {
        printf("ERROR - could not allocate block struct\n");
        return NULL;
    }
    // allocating the actual memory
    block->memory = (uint8_t*)REQUEST_MEMORY(block_size);
    if(!block->memory)
    {
        FREE_MEMORY(block, sizeof(Arena_Block));
        printf("ERROR - could not allocate block memory\n");
        return NULL;
    }

    //init the block members
    block->size = block_size;
    block->used = 0;
    block->next = NULL;

    //link into arena
    if (arena->current)   //if its not the first block, linking it to the last block before allocating it to current
        arena->current->next = block;
    else
        arena->first = block;

    arena->current = block;

    return block;
}

//allows for different alignment
static size_t align_to(size_t size, size_t alignment)
{
    return (size + (alignment -1)) & ~(alignment -1);
}

Arena* arena_init(size_t block_size, size_t alignment)
{
    //checking for 0 and must be a power of two
    if (alignment == 0 || (alignment & (alignment -1)))
    {
        printf("ERROR - alignment cannot be 0 and must be a power of two\n");
        return NULL;
    }

    if (block_size != align_to(block_size, alignment))
    {
        printf("WARNING - Mismatch with default Block Size and alignment\n");
        block_size = align_to(block_size, alignment);
        printf("New defualt_block_size based on your alignment: %lu\n", block_size);
    }

    //Init arena controller struct
    Arena* arena = (Arena*)REQUEST_MEMORY(sizeof(Arena));
    if (!arena)
    {
        printf("ERROR - arena_init REQUEST_MEMORY failed\n");
        return NULL;
    }


    //init fields
    arena->defualt_block_size = block_size;
    arena->total_allocated = 0;
    arena->alignment = alignment;
    arena->current = NULL;
    arena->first = NULL;

    // Create first block
    if(!arena_add_block(arena, block_size))
    {
        FREE_MEMORY(arena, sizeof(Arena));
        printf("ERROR - Failed to create first block");
        return NULL;
    }
    return arena;
}



void* arena_alloc(Arena* arena, size_t size, size_t* size_alloc)
{
    if (!arena || !size)
    {
        printf("arena? size: %p %lu\n", (void*)arena, size);
        printf("ERROR - arena or size are NULL\n");
        return NULL;
    }

    //align size to next multiple of 8 bytes
    size = align_to(size, arena->alignment);

    //check if current block has enough space
    if (!arena->current || arena->current->used + size > arena->current->size)
    {
        //new block if size is not enough
        if(!arena_add_block(arena, size))
            return NULL;
    }


    //get the pointer to the space
    void* ptr = arena->current->memory + arena->current->used;


    //updated current used and total used
    arena->current->used += size;
    arena->total_allocated += size;

    if (size_alloc != NULL)
        *size_alloc = size;

    return ptr;
}

void arena_reset(Arena* arena)
{
    if (!arena)
    {
        printf("ERROR - arena is already NULL before the reset\n");
        return;
    }

    //Marking all blocks as empty
    Arena_Block* block = arena->first;
    while(block)
    {
        block->used = 0;
        block = block->next;
    }

    arena->current = arena->first;
    arena->total_allocated = 0;
}

void* arena_realloc(Arena* arena, void* old_ptr, size_t new_size, size_t* out_size_alloc)
{
    if (!arena || !old_ptr || !new_size)
    {
        printf("ERROR - parameter are NULL\n");
        return NULL;
    }

    //allocate new space
    void* new_ptr = arena_alloc(arena, new_size, out_size_alloc);
    if (!new_ptr)
    {
        printf("ERROR - arena_realloc failed to allocate new memory\n");
        return NULL;
    }

    memcpy(new_ptr, old_ptr, new_size);

    if (out_size_alloc != NULL)
        *out_size_alloc = new_size;

    return new_ptr;
}


void arena_destroy(Arena* arena)
{
    if (!arena)
    {
        printf("ERROR - arena is already NULL before the destroy\n");
        return;
    }
    //FREE_MEMORY all blocks
    Arena_Block* block = arena->first;
    while(block)
    {
        Arena_Block* next = block->next;
        FREE_MEMORY(block->memory, block->size);
        FREE_MEMORY(block, sizeof(Arena_Block));
        block = next;
    }

    FREE_MEMORY(arena, sizeof(Arena));
}

void print_binary_32(const uint32_t var_32, uint8_t new_line)
{
    for (int i = 31; i >= 0; --i)
    {
        if (var_32 & (1<<i))
            printf("1");
        else printf("0");
    }
    if (new_line == NEWLINE_P)
        printf("\n");
}

void print_binary_16(const uint16_t var_16, uint8_t new_line)
{
    for (int i = 15; i >= 0; --i)
    {
        if (var_16 & (1<<i))
            printf("1");
        else printf("0");
    }
    if (new_line == NEWLINE_P)
        printf("\n");
}

void print_binary_8(const uint8_t var_8, uint8_t new_line)
{

    for (int i = 7; i >= 0; --i)
    {
        if (var_8 & (1<<i))
            printf("1");
        else printf("0");
    }
    if (new_line == NEWLINE_P)
        printf("\n");
}


static inline bool are_equal(String* a, String* b)
{
    if(a->count != b->count)
        return false;

    for(uint64_t index = 0; index < a->count; ++index)
    {
        if(a->data[index] != b->data[index])
            return false;
    }
    return true;
}
static inline bool in_bounds(String* a, uint64_t index)
{
    return index < a->count;
}

static inline String* string_init(uint64_t count, Arena* arena)
{
    String* s = NULL;

    if (arena != NULL)
    {
        s = (String*)arena_alloc(arena, sizeof(String) + (sizeof(uint8_t) *count), NULL);
        s->data = (uint8_t*)(s +1);
    }
    else
    {
        s = (String*)REQUEST_MEMORY(sizeof(String));
        s->data = (uint8_t*)REQUEST_MEMORY((sizeof(uint8_t) *count));
    }

    s->count = count;

    return s;
}

static inline void string_destroy(String* string)
{
    FREE_MEMORY(string->data, string->count);
    FREE_MEMORY(string, sizeof(String));
    string = NULL;
}

static String* read_entire_file(char* file_name, Arena* arena)
{
    String* s = NULL;

    FILE* file = fopen(file_name, "rb");

    if(file)
    {
        struct stat file_info;
        stat(file_name, &file_info);

        s = string_init(file_info.st_size, arena);
        if(s->data)
        {
            if (fread(s->data, s->count, 1, file) != 1)
            {
                fprintf(stderr, "ERROR - unable to read file %s\n", file_name);
                if (arena == NULL)
                    string_destroy(s);
            }
        }
        fclose(file);
    }
    else
        fprintf(stderr, "ERROR - unable to open file %s\n", file_name);

    return s;
}

static inline void string_print(String* string)
{
    for (uint64_t i = 0; i < string->count; ++i)
        printf("%c", string->data[i]);
}
static inline void string_println(String* string)
{
    for (uint64_t i = 0; i < string->count; ++i)
        printf("%c", string->data[i]);
    printf("\n");
}


#define EARTH_RADIUS_KM 6372.8
// Function to convert degrees to radians
static inline double deg2rad(double deg)
{
    return (deg * M_PI / 180.0);
}

static inline double squared(double x)
{
    return x * x;
}
typedef uint64_t u64;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t  u8;

typedef int64_t i64;
typedef int32_t i32;
typedef int16_t i16;
typedef int8_t  i8;

typedef float  f32;
typedef double f64;

typedef uint8_t b8;


#define array_count(arr) (sizeof(arr) / sizeof(arr[0]))

f64 sqrt_ce(const f64 input)
{
    __m128d x = _mm_set_sd(input);
    x =_mm_sqrt_pd(x);

    return _mm_cvtsd_f64(x);
}

f64 our_sin(const f64 x)
{
    f64 half_pi = M_PI /2;
    f64 abs_x   = fabs(x);
    f64 cal_x   = (abs_x > half_pi)
                  ? M_PI - abs_x
                  : abs_x;


    const f64 x2 = cal_x*cal_x;

    f64 result = 0x1.883c1c5deffbep-49;

    result = fma(result, x2, -0x1.ae43dc9bf8ba7p-41);
    result = fma(result, x2, 0x1.6123ce513b09fp-33);
    result = fma(result, x2, -0x1.ae6454d960ac4p-26);
    result = fma(result, x2, 0x1.71de3a52aab96p-19);
    result = fma(result, x2,-0x1.a01a01a014eb6p-13);
    result = fma(result, x2, 0x1.11111111110c9p-7);
    result = fma(result, x2, -0x1.5555555555555p-3);
    result = fma(result, x2, 0x1p0);
    result *=cal_x;

    return (x > 0)
           ? result
           : -result;
}

f64 our_cos(const f64 x)
{
    return our_sin(x + M_PI*0.5f);
}

f64 our_asin(f64 x)
{
    b8 over = false;
    if (x >= 0.7071067811865475244008443621048490392848359376884740365883f)
    {
        x = sqrt_ce(1-(x*x));
        over = true;
    }

    const f64 x2 = x*x;

    f64 res =0x1.dfc53682725cap-1;

    res = fma(res, x2, -0x1.bec6daf74ed61p1);
    res = fma(res, x2, 0x1.8bf4dadaf548cp2);
    res = fma(res, x2, -0x1.b06f523e74f33p2);
    res = fma(res, x2, 0x1.4537ddde2d76dp2);
    res = fma(res, x2, -0x1.6067d334b4792p1);
    res = fma(res, x2, 0x1.1fb54da575b22p0);
    res = fma(res, x2, -0x1.57380bcd2890ep-2);
    res = fma(res, x2, 0x1.69b370aad086ep-4);
    res = fma(res, x2, -0x1.21438ccc95d62p-8);
    res = fma(res, x2, 0x1.b8a33b8e380efp-7);
    res = fma(res, x2, 0x1.c37061f4e5f55p-7);
    res = fma(res, x2, 0x1.1c875d6c5323dp-6);
    res = fma(res, x2, 0x1.6e88ce94d1149p-6);
    res = fma(res, x2, 0x1.f1c73443a02f5p-6);
    res = fma(res, x2, 0x1.6db6db3184756p-5);
    res = fma(res, x2, 0x1.3333333380df2p-4);
    res = fma(res, x2, 0x1.555555555531ep-3);
    res = fma(res, x2, 0x1p0);

    res *= x;

    if (over)
        return M_PI/2 - res;
    else
        return res;
}

double haversine_distance_our_math(double x1, double y1, double x2, double y2)
{
    // latitudes to radians
    double lat1r = deg2rad(x1);
    double lat2r = deg2rad(x2);

    // Calculate the difference in latitudes and longitudes converted to radians
    double dLat = deg2rad(x2 - x1);
    double dLon = deg2rad(y2 - y1);

    // Apply the Haversine formula
    double a = squared(our_sin(dLat / 2))
               + our_cos(lat1r)
               * our_cos(lat2r)
               * squared(our_sin(dLon / 2));
    double c = 2 * our_asin(sqrt_ce(a));
    double distance = EARTH_RADIUS_KM * c;

    return distance;
}

double our_haversine_standard(double* points, uint64_t count)
{
    double distance = 0;
    for(uint64_t i = 0; i < count *4; i +=4)
    {
        double lat1r = deg2rad(points[i]);
        double lat2r = deg2rad(points[i+2]);

        double dLat = deg2rad(points[i+2] - points[i]);
        double dLon = deg2rad(points[i+3] - points[i+1]);

        double a = squared(our_sin(dLat / 2))
                   + our_cos(lat1r)
                   * our_cos(lat2r)
                   * squared(our_sin(dLon / 2));
        double c = 2 * our_asin(sqrt_ce(a));
        distance += (EARTH_RADIUS_KM * c);
    }

    return distance / count;
}

f64 our_haversine_A(f64* points, uint64_t count)
{
    f64 distance = 0;
    for(uint64_t i = 0; i < count <<2; i +=4)
    {
        f64 x1 = points[i];
        f64 y1 = points[i +1];
        f64 x2 = points[i +2];
        f64 y2 = points[i +3];

        const f64 rad = M_PI / 180;
        f64 lat1r = rad * x1;
        f64 lat2r = rad * x2;

        f64 dLat = (x2 - x1) * rad;
        f64 dLon = (y2 - y1) * rad;


        const f64 half_pi = M_PI/2.0;
        f64 s0 = our_sin(dLat/2.0);
        f64 s1 = our_sin(lat1r + half_pi); // cos(lat1r)
        f64 s2 = our_sin(lat2r + half_pi); // cos(lat2r)
        f64 s3 = our_sin(dLon/2.0);

        f64 a = s0*s0 + s1*s2*s3*s3;

        f64 sqrtA = sqrt_ce(a);


        // asin
        b8 over = false;
        if (sqrtA >= 0.7071067811865475244008443621048490392848359376884740365883f)
        {
            sqrtA = sqrt_ce(1-(sqrtA*sqrtA));
            over = true;
        }

        const f64 x_sqr = sqrtA*sqrtA;

        f64 res =0x1.dfc53682725cap-1;
        res = fma(res, x_sqr, -0x1.bec6daf74ed61p1);
        res = fma(res, x_sqr, 0x1.8bf4dadaf548cp2);
        res = fma(res, x_sqr, -0x1.b06f523e74f33p2);
        res = fma(res, x_sqr, 0x1.4537ddde2d76dp2);
        res = fma(res, x_sqr, -0x1.6067d334b4792p1);
        res = fma(res, x_sqr, 0x1.1fb54da575b22p0);
        res = fma(res, x_sqr, -0x1.57380bcd2890ep-2);
        res = fma(res, x_sqr, 0x1.69b370aad086ep-4);
        res = fma(res, x_sqr, -0x1.21438ccc95d62p-8);
        res = fma(res, x_sqr, 0x1.b8a33b8e380efp-7);
        res = fma(res, x_sqr, 0x1.c37061f4e5f55p-7);
        res = fma(res, x_sqr, 0x1.1c875d6c5323dp-6);
        res = fma(res, x_sqr, 0x1.6e88ce94d1149p-6);
        res = fma(res, x_sqr, 0x1.f1c73443a02f5p-6);
        res = fma(res, x_sqr, 0x1.6db6db3184756p-5);
        res = fma(res, x_sqr, 0x1.3333333380df2p-4);
        res = fma(res, x_sqr, 0x1.555555555531ep-3);
        res = fma(res, x_sqr, 0x1p0);

        res *= sqrtA;

        if (over)
            res = half_pi - res;

        res *= 2;

        distance += (EARTH_RADIUS_KM * res);
    }

    return distance / count;
}
f64 our_haversine_B(f64* points, uint64_t count)
{
    f64 distance = 0;
    for(uint64_t i = 0; i < count <<2; i+=4)
    {
        f64 x1 = points[i];
        f64 y1 = points[i +1];
        f64 x2 = points[i +2];
        f64 y2 = points[i +3];

        const f64 rad = M_PI/180;
        const f64 half_pi = M_PI/2;


        f64 dLon = (y2 - y1) * rad;
        f64 s3 = our_sin(dLon/2.0);

        f64 s2 = our_sin(fma(x2, rad, half_pi)); // cos(lat2r)

        f64 dLat = (x2 - x1) * rad;
        f64 s0 = our_sin(dLat/2.0);

        f64 s1 = our_sin(fma(x1, rad, half_pi)); // cos(lat1r)

        f64 a = s0*s0 + s1*s2*s3*s3;

        f64 sqrtA = sqrt_ce(a);


        // asin
        b8 over = false;
        if (sqrtA >= 0.7071067811865475244008443621048490392848359376884740365883f)
        {
            sqrtA = sqrt_ce(1-(sqrtA*sqrtA));
            over = true;
        }

        const f64 x_sqr = sqrtA*sqrtA;

        f64 res =0x1.dfc53682725cap-1;
        res = fma(res, x_sqr, -0x1.bec6daf74ed61p1);
        res = fma(res, x_sqr, 0x1.8bf4dadaf548cp2);
        res = fma(res, x_sqr, -0x1.b06f523e74f33p2);
        res = fma(res, x_sqr, 0x1.4537ddde2d76dp2);
        res = fma(res, x_sqr, -0x1.6067d334b4792p1);
        res = fma(res, x_sqr, 0x1.1fb54da575b22p0);
        res = fma(res, x_sqr, -0x1.57380bcd2890ep-2);
        res = fma(res, x_sqr, 0x1.69b370aad086ep-4);
        res = fma(res, x_sqr, -0x1.21438ccc95d62p-8);
        res = fma(res, x_sqr, 0x1.b8a33b8e380efp-7);
        res = fma(res, x_sqr, 0x1.c37061f4e5f55p-7);
        res = fma(res, x_sqr, 0x1.1c875d6c5323dp-6);
        res = fma(res, x_sqr, 0x1.6e88ce94d1149p-6);
        res = fma(res, x_sqr, 0x1.f1c73443a02f5p-6);
        res = fma(res, x_sqr, 0x1.6db6db3184756p-5);
        res = fma(res, x_sqr, 0x1.3333333380df2p-4);
        res = fma(res, x_sqr, 0x1.555555555531ep-3);
        res = fma(res, x_sqr, 0x1p0);

        res *= sqrtA;

        if (over)
            res = half_pi - res;

        res *= 2;

        distance += (EARTH_RADIUS_KM * res);
    }

    return distance / count;
}

f64 our_haversine_C(f64* points, uint64_t count)
{
    f64 distance = 0;
    const f64 sum_coef = (2*EARTH_RADIUS_KM) / (f64)count;
    for(uint64_t i = 0; i < count <<2; i+=4)
    {
        f64 x1 = points[i];
        f64 y1 = points[i +1];
        f64 x2 = points[i +2];
        f64 y2 = points[i +3];

        const f64 rad = M_PI / 180;
        f64 lat1r = rad * x1;
        f64 lat2r = rad * x2;

        f64 dLat = (x2 - x1) * rad;
        f64 dLon = (y2 - y1) * rad;


        const f64 half_pi = M_PI/2.0;
        f64 s0 = our_sin(dLat/2.0);
        f64 s1 = our_sin(lat1r + half_pi); // cos(lat1r)
        f64 s2 = our_sin(lat2r + half_pi); // cos(lat2r)
        f64 s3 = our_sin(dLon/2.0);

        f64 a = s0*s0 + s1*s2*s3*s3;

        f64 sqrtA = sqrt_ce(a);


        // asin
        b8 over = false;
        if (sqrtA >= 0.7071067811865475244008443621048490392848359376884740365883f)
        {
            sqrtA = sqrt_ce(1-(sqrtA*sqrtA));
            over = true;
        }

        const f64 x_sqr = sqrtA*sqrtA;

        f64 res =0x1.dfc53682725cap-1;
        res = fma(res, x_sqr, -0x1.bec6daf74ed61p1);
        res = fma(res, x_sqr, 0x1.8bf4dadaf548cp2);
        res = fma(res, x_sqr, -0x1.b06f523e74f33p2);
        res = fma(res, x_sqr, 0x1.4537ddde2d76dp2);
        res = fma(res, x_sqr, -0x1.6067d334b4792p1);
        res = fma(res, x_sqr, 0x1.1fb54da575b22p0);
        res = fma(res, x_sqr, -0x1.57380bcd2890ep-2);
        res = fma(res, x_sqr, 0x1.69b370aad086ep-4);
        res = fma(res, x_sqr, -0x1.21438ccc95d62p-8);
        res = fma(res, x_sqr, 0x1.b8a33b8e380efp-7);
        res = fma(res, x_sqr, 0x1.c37061f4e5f55p-7);
        res = fma(res, x_sqr, 0x1.1c875d6c5323dp-6);
        res = fma(res, x_sqr, 0x1.6e88ce94d1149p-6);
        res = fma(res, x_sqr, 0x1.f1c73443a02f5p-6);
        res = fma(res, x_sqr, 0x1.6db6db3184756p-5);
        res = fma(res, x_sqr, 0x1.3333333380df2p-4);
        res = fma(res, x_sqr, 0x1.555555555531ep-3);
        res = fma(res, x_sqr, 0x1p0);

        res *= sqrtA;

        if (over)
            res = half_pi - res;
        res *= 2;

        distance = fma(res, sum_coef, distance);
    }

    return distance;
}

double haversine_distance(double x1, double y1, double x2, double y2)
{
    // latitudes to radians
    double lat1r = deg2rad(x1);
    double lat2r = deg2rad(x2);

    // Calculate the difference in latitudes and longitudes converted to radians
    double dLat = deg2rad(x2 - x1);
    double dLon = deg2rad(y2 - y1);

    // Apply the Haversine formula
    double a = squared(sin(dLat / 2)) + cos(lat1r) * cos(lat2r) * squared(sin(dLon / 2));
    double c = 2 * asin(sqrt(a));
    double distance = EARTH_RADIUS_KM * c;

    return distance;
}
double calculate_haversine(double* points, const uint64_t count)
{
    double distance = 0;
    for(uint64_t i = 0; i < count *4; i +=4)
        distance += haversine_distance(points[i], points[i +1], points[i +2], points[i +3]);

    return distance / count;
}

double calculate_our_haversine(double* points, uint64_t count)
{
    double distance = 0;
    for(uint64_t i = 0; i < count *4; i +=4)
        distance += haversine_distance_our_math(points[i], points[i +1], points[i +2], points[i +3]);

    return distance / count;
}

Deconstructed_Pointer deconst_ptr(void* ptr)
{
    uint64_t p = (uint64_t)ptr;
    printf("  0x%016lx\n", (uintptr_t)ptr);
    Deconstructed_Pointer d_ptr = {0};

    d_ptr.PML4_table                   = (uint16_t)((p >> 39) & LEVEL_BITMASK);
    d_ptr.page_directory_pointer_table = (uint16_t)((p >> 30) & LEVEL_BITMASK);
    d_ptr.page_directory               = (uint16_t)((p >> 21) & LEVEL_BITMASK);
    d_ptr.page_table                   = (uint16_t)((p >> 12) & LEVEL_BITMASK);
    d_ptr.offset                       = (uint32_t)p & 0xFFF;
    d_ptr.page_type                    = NORMAL_4K;

    return d_ptr;
}
Deconstructed_Pointer deconst_ptr_2MB(void* ptr)
{
    uint64_t p = (uint64_t)ptr;
    Deconstructed_Pointer d_ptr = {0};

    d_ptr.PML4_table                   = (uint16_t)((p >> 39) & LEVEL_BITMASK);
    d_ptr.page_directory_pointer_table = (uint16_t)((p >> 30) & LEVEL_BITMASK);
    d_ptr.page_directory               = (uint16_t)((p >> 21) & LEVEL_BITMASK);
    d_ptr.offset                       = p & 0x1FFFFF;
    d_ptr.page_type                    = BIG_2MB;

    return d_ptr;
}
Deconstructed_Pointer deconst_ptr_1GB(void* ptr)
{
    uint64_t p = (uint64_t)ptr;
    Deconstructed_Pointer d_ptr = {0};

    d_ptr.PML4_table                   = (uint16_t)((p >> 39) & LEVEL_BITMASK);
    d_ptr.page_directory_pointer_table = (uint16_t)((p >> 30) & LEVEL_BITMASK);
    d_ptr.offset                       = p & 0x3FFFFFFF;
    d_ptr.page_type                    = BIG_1GB;

    return d_ptr;
}
void _print_pointer_info(Deconstructed_Pointer ptr)
{
    printf("PLM4_table: %hu | page_directory_pointer_table: %hu ", ptr.PML4_table, ptr.page_directory_pointer_table);
    switch (ptr.page_type)
    {
    case NORMAL_4K:
        printf("| page_directory: %hu | page_table: %hu ", ptr.page_directory, ptr.page_table);
        break;
    case BIG_2MB:
        printf("| page_directory: %hu ", ptr.page_directory);
        break;
    }
    printf("| offset: %u\n", ptr.offset);
}
void print_pointer_info(void* ptr, uint8_t page_type)
{
    uint64_t p = (uint64_t)ptr;
    for (int32_t i = 63; i >= 0; --i)
    {
        if (p & ((uint64_t)1 << i))
            printf("1");
        else
            printf("0");
    }
    printf("  0x%016lx\n", (uintptr_t)ptr);
    switch (page_type)
    {
    case NORMAL_4K:
        _print_pointer_info(deconst_ptr(ptr));
        break;
    case BIG_2MB:
        _print_pointer_info(deconst_ptr_2MB(ptr));
        break;
    case BIG_1GB:
        _print_pointer_info(deconst_ptr_1GB(ptr));
        break;
    }
}
#endif // PAP_HELPER_H_IMPLEMENTATION
