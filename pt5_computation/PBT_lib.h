#ifndef PBT_LIB
#define PBT_LIB
#pragma once

#include <stdio.h>
#include <stdint.h>
#include <float.h>

typedef uint64_t u64;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t  u8;
typedef int64_t  i64;
typedef int32_t  i32;
typedef int16_t  i16;
typedef int8_t   i8;
typedef float    f32;
typedef double   f64;
typedef uint8_t  b8;
#define true     1
#define false    0

/* enum underlying types (enum : type) are only ISO C as of C23; GCC/Clang
   accept it as an extension in their default (gnu*) dialect, but reject it
   like any other extension once strict conformance is requested (-std=cNN,
   which defines __STRICT_ANSI__) - most strictly under -pedantic-errors.
   Falls back to a plain enum (default int storage) in that case. */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
#define PBT_ENUM_BASE(type) : type
#elif (defined(__GNUC__) || defined(__clang__)) && !defined(__STRICT_ANSI__)
#define PBT_ENUM_BASE(type) : type
#else
#define PBT_ENUM_BASE(type)
#endif

#define BYTE_SIZE  1
#define WORD_SIZE  2
#define DWORD_SIZE 4
#define QWORD_SIZE 8

#define PBT_STR_SIZE 256

typedef struct Rng Rng;
typedef struct PBT_Context PBT_Context;
typedef struct PBT_Tag_Value PBT_Tag_Value;
typedef struct PBT_Test PBT_Test;
typedef struct PBT_Tag PBT_Tag;
typedef struct PBT_Collection PBT_Collection;
typedef struct PBT_Generator PBT_Generator;
typedef struct PBT_Generator_Info PBT_Generator_Info;
typedef struct PBT_MultiInfo PBT_MultiInfo;
typedef struct State_Transition_Gen State_Transition_Gen;

typedef enum PBT_ENUM_BASE(u8)
{
    Single_Thread,

    /* SUT & model for use in Multi-threaded testing */
    Mode_SUT,
    Mode_Model,
}
SM_Mode;

typedef enum PBT_ENUM_BASE(u8)
{
    Sequence_Testing,
    Final_Printout_Run
}
SM_State;

typedef enum PBT_ENUM_BASE(u8)
{
    Ret_Passed,
    Ret_Failed,

    Ret_Pre_Cond_Failed,

    Ret_Rng_Reroll,

    Ret_Count,
}
SM_Return;


enum PBT_Runner_Flags
{
    PBT_PRINT_ALL      = (1<<0), // prints all tests to file

    PBT_LABEL_EXAMPLE  = (1<<1), // prints to stdout the first example of each label

    PBT_SHRINK_TRACE   = (1<<2), // prints the shrink trace to file

    PBT_PRINT_OFFSET_AND_SIZE = (1<<3)
};

/* ------ HOW TO USE ------ */

extern PBT_Context pbt_global_ctx;
/* Initialise the global context */
#define PBT_START(flags, output_file) pbt_global_ctx_init(&pbt_global_ctx, flags, output_file)
/* to initialise the runner with either a set seed, or seed and stream */
#define PBT_START_SEED(flags, seed, output_file) pbt_global_ctx_init_seed(&pbt_global_ctx, flags, seed, output_file)
#define PBT_START_SEED_STREAM(flags, seed, stream, output_file) pbt_global_ctx_init_seed_stream(&pbt_global_ctx, flags, seed, stream, output_file)


/* function macros
   -> user_named give you the ability to name the parameter
      for use in the function */


/* PBT_Printing function */
typedef void (*PBT_Print)(PBT_Test* pbt_private_test, void* user_named, FILE* fp);
/*  user_named = void* pointing to the test
    - dependent on which testing mode is being used
    property-based: test member of PBT_Property_Test struct
    model-based:    model member of PBT_Model_Test struct
    state-machine:  model member of PBT_Model_Test struct

    also tag are available

   fp will be sent NULL when printing to terminal
   - best practise would be to use fprintf, and then
     at the start if (fp == NULL) fp = stdout;
*/
#define PBT_PRINT(name, user_named) void name(PBT_Test* pbt_private_test, void* user_named, FILE* fp)


/* PBT_Labelling function */
typedef const char* (*PBT_Label)(PBT_Test* pbt_private_test, void* user_named);
/*  user_named = void* pointing to the test
    - dependent on which testing mode is being used
    property-based: test member of PBT_Property_Test struct
    model_based:    PBT_Model_Test allow checks of both the sut and model
    state-machine:  just the Model to be sent in (we assume black box style testing)

    Plus Tags are able to be checked
*/
#define PBT_LABEL(func_name, user_named) const char* func_name(PBT_Test* pbt_private_test, void* user_named)


/* Tags

   Using pbt_tag(info, "tag") with all the tag able features
   to apply a tag to the feature

  add_RNG
   -> property-based to build in generators
   -> model-based to have access in generators & functions under test
      as well as there abstract counterparts
*/


#define PBT_TAG_MAX_SIZE 32
typedef struct PBT_Tag_Value
{
    void* misc;
    const char* tag;
} PBT_Tag_Value;
PBT_Tag pbt_tag(void* misc, const char* tag);

// used to get the pointer to the tagged feature
#define get_tag(tag) pbt_get_tag(pbt_private_test, tag)

// used at a point of failure to provide extra information
#define counter(fmt, ...) snprintf(pbt_private_test->counter_example, PBT_STR_SIZE, fmt, ##__VA_ARGS__)

// macro to pass around PBT_Test* if counter, etc if needed to sub-routines
#define pbt_test pbt_private_test

// after calling *_RUN, the library will free all associated memory with the test

typedef enum
{
    PBT_Testing_Property_Based,
    PBT_Testing_Model_Based,
    PBT_Testing_State_Machine,
} PBT_Testing_Type;

/* ======================================================================
   Property-Based Testing
   ======================================================================*/


typedef struct
{
    void* test;         /* to be built in the generator function, is sent into the Property check
                           if is left NULL after the gen, test = structure */

    void* structure;    // user_defined structure if given in prop_Add_Struct(...), otherwise NULL
} PBT_Property_Test;


typedef void (*Prop_Generator)(PBT_Test* pbt_private_test, PBT_Property_Test* user_named);
// user_named name = PBT_Property_Test* to the PBT_Property_Test struct
#define PROP_GENERATOR(func_name, user_named) void func_name(PBT_Test* pbt_private_test, PBT_Property_Test* user_named)

typedef void (*Property_Test)(PBT_Test* __test, void* user_named, b8* __passed);
/*
    set up with 3 macros
    PROPERTY_TEST    -> the function
    prop("prop_str") -> property that is under test
    prop_Failed      -> when a failure case is hit

eg:
...
    prop("x > 5")
    {
        if (x <= 5)
        {
            counter("x <= 5!!! %u", x);
            prop_Failed;
        }
    }
...

    user_named name = void* to the PBT_Property_Test member test
*/
#define PROPERTY_TEST(func_name, user_named) void func_name(PBT_Test* pbt_private_test, void* user_named, b8* __passed)
#define prop(prop_name_str) if (*__passed) {pbt_private_test->prop_name = prop_name_str; pbt_add_propName(pbt_private_test, pbt_private_test->prop_name);} if (*__passed)
// macro to put in loops to stop if the test has already fail
#define propPassing __passed
#define prop_Failed *__passed = false

// before handing the failed test over to the user_defined shrinker, pbt will try and shrink the generated value as much as possible, but will stop after 1000 shrinks
// return is a shrink count
typedef u64 (*Prop_Shrinker)(PBT_Test* test, PBT_Property_Test* user_named);
// user_named name = PBT_Property_Test* to the PBT_Property_Test struct
#define PROP_SHRINKER(func_name, user_named) u64 func_name(PBT_Test* pbt_private_test, PBT_Property_Test* user_named)

typedef void (*Prop_Between)(PBT_Property_Test* user_named);
// user_named name = PBT_Property_Test* to the PBT_Property_Test struct
#define PROP_BETWEEN(func_name, user_named) void func_name(PBT_Property_Test* user_named)

typedef void (*Prop_After)(PBT_Property_Test* user_named);
// user_named name = PBT_Property_Test* to the PBT_Property_Test struct
#define PROP_AFTER(func_name, user_named) void func_name(PBT_Property_Test* user_named)


/* generator -> (NULLABLE) if NULL, the generated rng call we will passed* into the property directly
                           *only the first tagged call
   between   -> (NULLABLE) called in between checks
   after     -> (NULLABLE) called after check and shrinking
*/
#define init_Prop_Test(_generator, _between, _after) PBT_Test* pbt_private_test = pbt_test_init(PBT_Testing_Property_Based); \
                                   pbt_private_test->prop_test->generator = _generator; pbt_private_test->prop_test->between = _between; pbt_private_test->prop_test->after = _after;
// optional structure to be sent through to the generator
#define prop_Add_Struct(_structure) pbt_private_test->prop_test->testing.structure = _structure
/*
   property -> the property to be tested

   label, shrinker, print are all optional. if NULL, the default pbt routines will be tried
   test_count -> how many checks to run
   info       -> information string to be displayed with test
   flags      -> see enum RUN_Flags
*/
#define PROP_RUN(property, label, shrinker, print, test_count, flags, info) pbt_property_run(pbt_private_test, property, label, shrinker, print, test_count, flags, info)

enum RUN_Flags
{
    PBT_NO_LIB_SHRINKING = (1<<0), /* will skip the lib shrinking step
                                     good for complex data structure,
                                     or many rng calls to shrink with
                                     user defined shrinker */

    PBT_NO_GEN_BETWEEN_SHRINKING = (1<<1) /* will skip the generatoring/between
                                             functions during check from
                                             user_defined shrinker */
};

/* ======================================================================
   Model-Based Testing
   ====================================================================== */

typedef struct
{
    void* model;
    void* sut;    // system under test
} PBT_Model_Test;

typedef b8 (*Model_CMP)(PBT_Test* pbt_private_test, PBT_Model_Test* user_named);
// user_named name = PBT_Model_Test* to the PBT_Model_Test struct
#define MODEL_CMP(func_name, user_named) b8 func_name(PBT_Test* pbt_private_test, PBT_Model_Test* user_named)

typedef void (*Model_Between)(PBT_Model_Test* user_named);
// user_named name = PBT_Model_Test* to the PBT_Model_Test struct
#define MODEL_BETWEEN(func_name, user_named) void func_name(PBT_Model_Test* user_named)

typedef void (*Model_After)(PBT_Model_Test* user_named);
// user_named name = PBT_Model_Test* to the PBT_Model_Test struct
#define MODEL_AFTER(func_name, user_named) void func_name(PBT_Model_Test* user_named)

typedef void (*Model_Generator)(PBT_Test* __test, PBT_Model_Test* user_named);
// user_named name = PBT_Model_Test* to the PBT_Model_Test struct
#define MODEL_GEN(func_name, user_named) void func_name(PBT_Test* pbt_private_test, PBT_Model_Test* user_named)

typedef u64 (*Model_Shrinker)(PBT_Test* test, PBT_Model_Test* user_named);
// user_named name = PBT_Model_Test* to the PBT_Model_Test struct
#define MODEL_SHRINKER(func_name, user_named) u64 func_name(PBT_Test* pbt_private_test, PBT_Model_Test* user_named)

typedef void (*Model_Test)(PBT_Test* __test, PBT_Model_Test* user_named, b8* __passed);
/*
   use the 2 macros:
   prop, prop_Failed
   treated same structure as PROPERTY_TEST()
      see the Property-Based for instruction

    in Model-Based:
      user_named name = PBT_Model_Test* to the PBT_Model_Test struct
*/
#define MODEL_TEST(func_name, user_named) void func_name(PBT_Test* pbt_private_test, PBT_Model_Test* user_named, b8* __passed)
// used throughout the PROPERTY_TEST to call the MODEL_CMP
#define MODEL_CHECK if (*__passed) {if (!pbt_private_test->model_test->cmp(pbt_private_test, &pbt_private_test->model_test->testing)){*__passed = false; return;}}\
                    else return;

/* generator -> called before to build the model and sut
   cmp       -> function used to test the model and sut match
   between   -> (NULLABLE) called in between checks
   after     -> (NULLABLE) called after check and shrinking
*/
#define init_Model_Test(_generator, _cmp, _between, _after) PBT_Test* pbt_private_test = pbt_test_init(PBT_Testing_Model_Based); \
                                   pbt_private_test->model_test->generator = _generator; pbt_private_test->model_test->between = _between; pbt_private_test->model_test->after = _after; pbt_private_test->model_test->cmp = _cmp;

// adds a sut or model to be sent through if not being made completely in gen
#define model_Add_SUT(_sut) pbt_private_test->model_test->testing.sut       = _sut
#define model_Add_Model(_model) pbt_private_test->model_test->testing.model = _model

/*
   model_test -> the model test to be run

   label, shrinker, print are all optional. if NULL, the default pbt routines will be tried
   test_count -> how many checks to run
   info       -> information string to be displayed with test
   flags      -> see enum RUN_Flags
*/
#define MODEL_RUN(model_test, label, shrinker, print, test_count, flags, info) pbt_model_run(pbt_private_test, model_test, label, shrinker, print, test_count, flags, info)

/* ======================================================================
   State-Machine Testing
   ====================================================================== */


/***************************************************************
 State-Function Macros


 STATE_SETUP(func, user_named, ...)
 - func = name of the function
 - user_named = user given name to the parameter PBT_Model_Test*
 - ... = VA_ARGs of add_RNG(...)

 Where you set up the SUT and Model for testing. Be default is
 ran at the start of every sequence, otherwise there is a flag
 for one-time set up only.
 --------------------------------------------------------------

 STATE_BETWEEN(func, user_named)
 - func = name of function
 - user_named = user given name to the parameter PBT_Model_Test*

 Called after every sequence to reset or destroy SUT and model.
 --------------------------------------------------------------

 STATE_AFTER(func, user_named) *optional
 - func = name of function
 - user_named = user given name to the parameter PBT_Model_Test*

 Called once at the very end of the test.
 Can be used for situations like, if there is a big build
 structure that only needs reset between, and one big tear down
 at the end.
 **************************************************************/

typedef void (*State_SetUp)(PBT_Test* pbt_private_test, PBT_Model_Test* user_named, SM_Return* pbt_private_ret, const SM_State pbt_private_state, const SM_Mode pbt_private_mode);
#define STATE_SETUP(func, user_named, ...) void private_##func##_rng(PBT_Test* pbt_private_test) {__VA_ARGS__} \
                    void func(PBT_Test* pbt_private_test, PBT_Model_Test* user_named, SM_Return* pbt_private_ret,  const SM_State pbt_private_state, const SM_Mode pbt_private_mode)

typedef void (*State_Between)(PBT_Model_Test* user_named, const SM_Mode pbt_private_mode);
#define STATE_BETWEEN(func, user_named) void func(PBT_Model_Test* user_named, const SM_Mode pbt_private_mode)

typedef void (*State_After)(PBT_Model_Test* user_named, const SM_Mode pbt_private_mode);
#define STATE_AFTER(func, user_named) void func(PBT_Model_Test* user_named, const SM_Mode pbt_private_mode)

#define STATE_PRINT(name, user_named) void name(PBT_Test* pbt_private_test, PBT_Model_Test* user_named, FILE* fp)

/***************************************************************
  State-Transition Generator
  *optional

  STATE_GEN(func, user_named)
  - func = name of function
  - user_named = user given name to the parameter PBT_Model_Test*

  Is used to generate specific state-transitions based off the
  model state.

  E.g:
  STATE_GEN(cb_gen, test)
  {
    CB_Model* m     = test->model;
    const u64 count = abstr_CB_count(m);

    if (count == 0)
    {
        Transition(cb_push, 80);
        Transition(cb_count, 20);
    }
    else if (count == m->size)
    {
        Transition(cb_get, 80);
        Transition(cb_count, 20);
    }
  }
  the Transition's second argument work the same as the try hit
  percent, so you can have multi choices.

  The function can also end with no choices being given, and in
  that case the lib will randomly select from the given transition,
  using the try-hit-rate if given.

  user_named name = PBT_Model_Test* to the PBT_Model_Test struct

 **************************************************************/
typedef void (*State_Gen)(PBT_Test* test, PBT_Model_Test* user_named, State_Transition_Gen* state_gen, const u8 pbt_private_mode);
#define STATE_GEN(func, user_param) void func(PBT_Test* pbt_private_test, PBT_Model_Test* user_param, State_Transition_Gen* state_gen, const u8 pbt_private_mode)


/***************************************************************
 State-Transition Function
 *at least one required

 STATE_TRANSITION(func, param, ...)
 - func = name of the function
 - user_named = user given name to the parameter PBT_Model_Test*
 - ... = VA_ARGs of add_RNG(...)

 The meat and potatoes of the testing, where you define your
 state-transition's and how the SUT and the Model interact

 --------------------------------------------------------------
 State-Transition helper macros

 PRE_COND(condition)
 used to check on state before running the rest of the function.
 - if the condition is NOT meet, then the test will try and pick
   another state-transition.


 POST_COND(condition)
 *required. Normal State-Machine testing at least one POST_COND.
 Used to check state-transition's with a observable state. where
 we test the SUT's state with the Model's state
 - if condition is NOT meet, it is treated as a failure case,
   and the library will begin the shrinking process


 RNG_REROLL(condition)
 if condition IS meet re-rolls the current RNG and call's the
 function again


 TRACE(fmt, ...)
 - accepts format and args just like printf
 turned on during the shortest failure run, to allow for easy
 printouts of what happened to case the failure state


 Symbolic Reference's
 in program's sometime you get a handle, and you want to test
 same model against the same handle.
 sym_ref's are a way to match a handle to a given spot of memory
 it uses a hashmap under the hood where the key is the handle

 void* add_sym_ref(handle, size)
 -take the handle and gives you back a slot of memory of size
 -guarantees zeroed memory
 void* get_sym_ref(handle)
 - uses the handle to give you back the corresponding memory slot
 - NULL if not found
 delete_sym_ref(handle)
 - deletes a sym_ref slot

 **************************************************************/

typedef void (*State_Transition)(PBT_Test* pbt_private_test, PBT_Model_Test* user_named, SM_Return* pbt_private_ret, const SM_State pbt_private_state, const SM_Mode pbt_private_mode, void* pbtPrivateMulti);
#define STATE_TRANSITION(func, user_named, ...) void private_##func##_rng(PBT_Test* pbt_private_test) {__VA_ARGS__} \
                        void func(PBT_Test* pbt_private_test, PBT_Model_Test* user_named, SM_Return* pbt_private_ret, const SM_State pbt_private_state, const SM_Mode pbt_private_mode, void* pbtPrivateMulti)

#define PRE_COND(condition)  if (pbt_private_mode == Single_Thread && !(condition)) {*pbt_private_ret = Ret_Pre_Cond_Failed; return;}
#define POST_COND(condition, fmt, ...) if (pbt_private_mode == Single_Thread && !(condition)){*pbt_private_ret = Ret_Failed; if (pbt_private_state == Final_Printout_Run) snprintf(pbt_private_test->counter_example, PBT_STR_SIZE, fmt, ##__VA_ARGS__); }

#define TRACE(fmt, ...) if (pbt_private_state == Final_Printout_Run) printf("\t{ " fmt " }\n", ##__VA_ARGS__)

#define add_sym_ref(handle, size) pbt_new_sym_ref(pbt_private_test, handle, size)
#define get_sym_ref(handle) pbt_get_sym_ref(pbt_private_test, handle)
#define delete_sym_ref(handle) pbt_remove_sym_ref(pbt_private_test, handle)

#define RNG_REROLL(condition) if (pbt_private_state == Sequence_Testing && (condition)) {*pbt_private_ret = Ret_Rng_Reroll; return; }

/***************************************************************
 State-Machine Test Setup

 In a function use the following helper macros

 init_State_Machine(setup, between, after)
 - where they are the STATE_... functions
 - after is optional

 add_State_Transition(state_transition, percentage)
 - state_transition = state_transition function
 - *optional, percentage = (whole number 1-100) the library will
   aim for the hit percentage of the state-transition,
   left out will be equally likely



 add_Goal(goal_function) *for State-Space searching mode
 - goal_func = function of a goal test, must be: b8 (function)(sut*)

 Then call:
 STATE_MACHINE_RUN(state_gen, print, test_count, flags, info)
 - state_gen (NULLABLE) = STATE_GEN function
 - print (NULLABLE) = print function. if NULL then lib default
                      will be used
 - test_count = number of sequence's to be check
 - flags = see below
 - info = test name/info to be printed out

 **************************************************************/

#define init_State_Machine(_setup, _between, _after) PBT_Test* pbt_private_test = pbt_test_init(PBT_Testing_State_Machine); \
                         pbt_add_state_setup(pbt_private_test, _setup, private_##_setup##_rng, #_setup); pbt_private_test->state_machine->between = _between; pbt_private_test->state_machine->after = _after ;


#define add_State_Transition(...) add_State_Transition_(__VA_ARGS__, 0)
#define add_Goal(goal_func) pbt_add_goal(pbt_private_test, goal_func)

enum State_Machine_Flags
{
    PBT_ONE_TIME_SETUP     = (1<<0), /* Setup is only done once at start */

    PBT_STATE_SPACE_SEARCH = (1<<1), /* Enables State Space search mode.
                                        Requires a goal test to be provided by add_Goal
                                        In State-Space searching mode, only the SUT is
                                        to be used. */

    PBT_KEEP_TRYING        = (1<<2), /* Putting through this flag will keep trying to
                                        find a shorter sequence in the given test_count.
                                        If a shorter sequence is found it will reset the
                                        count. It will stop once no shorter sequence's
                                        have been found */


    PBT_MULTI_THREAD_TEST  = (1<<3), /* Initialises multi-threaded testing.
                                        Requires specific versions of the macros to be used
                                        in the STATE_TRANSITION'S of programs to be testing
                                        with multiple threads */

};
#define STATE_MACHINE_RUN(gen, print, test_count, flags, info) pbt_state_machine_run(pbt_private_test, gen, (PBT_Print)print, test_count, flags, info)



/* ============================================================
   Random Generators
   ============================================================*/
typedef enum PBT_ENUM_BASE(u8)
{
    PBT_Uint,
    PBT_Int,
    PBT_Flt,

    PBT_Bool,

    PBT_Char,
    PBT_String,

    PBT_Array,

    PBT_Buffer,

    PBT_Struct,
}
PBT_Generator_type;


/* __VA_ARGS__ with pbt_tag()'s
   used after a test is initialised and before **_RUN is called
   e.g:
    init_Prop_Test(myGen, myBetween, NULL)

    add_RNG(1, pbt_tag(pbt_int(-10, 5, DWORD_SIZE), "tag:i32"));
    add_RNG(1, pbt_tag(pbt_u64, "tag:u64"));

    add_RNG(1, pbt_tag(pbt_struct("Pair_i32", 2,
                                        pbt_i32,
                                        pbt_i32), "tag:pair"));

    add_RNG(2, pbt_tag(pbt_uint(1, BUF_MAX_LEN, 8), "tag:len"),
               pbt_tag(pbt_array(pbt_i64, BUF_MAX_LEN), "tag:arr"));

    add_RNG(1, pbt_array(pbt_struct("point", 2, pbt_u8, pbt_i32), 3), "tag:arr_struct");

    add_RNG(1, pbt_struct("arr_struct", 2,
                                    pbt_i8,
                                    pbt_array(pbt_struct("point", 2,
                                                             pbt_u8,
                                                             pbt_i32), 3)),
             "tag:struct_w_inner_arr_struct");   */
#define add_RNG(count, ...) pbt_add_rng(pbt_private_test, count, __VA_ARGS__);

/* bool */
#define pbt_bool pbt_gen_setup_uint(PBT_Bool, 0, 1, BYTE_SIZE)

/* unsigned ints */
#define pbt_u64 pbt_gen_setup_uint(PBT_Uint, 0, UINT64_MAX, QWORD_SIZE)
#define pbt_u32 pbt_gen_setup_uint(PBT_Uint, 0, UINT32_MAX, DWORD_SIZE)
#define pbt_u16 pbt_gen_setup_uint(PBT_Uint, 0, UINT16_MAX, WORD_SIZE)
#define pbt_u8  pbt_gen_setup_uint(PBT_Uint, 0, UINT8_MAX, BYTE_SIZE)

/* signed ints */
#define pbt_i64 pbt_gen_setup_int(PBT_Int, INT64_MIN,  INT64_MAX, QWORD_SIZE)
#define pbt_i32 pbt_gen_setup_int(PBT_Int, INT32_MIN,  INT32_MAX, DWORD_SIZE)
#define pbt_i16 pbt_gen_setup_int(PBT_Int, INT16_MIN,  INT16_MAX, WORD_SIZE)
#define pbt_i8  pbt_gen_setup_int(PBT_Int, INT8_MIN,  INT8_MAX, BYTE_SIZE)

/* floating-points
 - full range - straight bit copy of u64 */
#define pbt_f64 pbt_gen_setup_flt(PBT_Flt, -DBL_MAX, DBL_MAX, QWORD_SIZE)
#define pbt_f32 pbt_gen_setup_flt(PBT_Flt, -FLT_MAX, FLT_MAX, DWORD_SIZE)
/* [0 to 1) - 52 bit mantissa */
#define pbt_decimal pbt_gen_setup_flt(PBT_Flt, 0, 0.99999999999, QWORD_SIZE)

/* ranges
 - inclusive [min, max]
 - size controls the variable size (1, 2, 4, 8) bytes */
#define pbt_uint(min, max, size) pbt_gen_setup_uint(PBT_Uint, min,  max, size)
#define pbt_int(min, max, size)  pbt_gen_setup_int(PBT_Int, min,  max, size)
#define pbt_flt(min, max, size)  pbt_gen_setup_flt(PBT_Flt, min,  max, size)

/* char & strings */
typedef enum PBT_ENUM_BASE(u8)
{
    PBT_Char_Printable,
    PBT_Char_Printable_With_Null,
    PBT_Char_All_Without_Null,
    PBT_Char_All
}
PBT_Char_Type;
// enum controls types of chars that can generated
#define pbt_char(type) pbt_gen_setup_char(type)

#define PBT_Printable 1
// produces string length -1 and always '\0' terminated, only_printable(true) or false for also control chars
#define pbt_str(size, printable) pbt_gen_setup_str(size, printable)

/* array
   - takes a pbt_type and the size
   - can also be a member of a struct
   - for char[] with char_type == PBT_Char_Printable_Null
     it will always end the buffer with '\0'            */
#define pbt_array(type, count) pbt_gen_setup_array(type, count)

/* buffer
   - provides a ptr to a buffer filled with random bytes */
#define pbt_buf(size) pbt_gen_setup_buffer(size)

/* structs */
#define pbt_struct(name, field_count,  ...) pbt_gen_struct(name, field_count, __VA_ARGS__)


/* untracted random calls
   -> lib will not track the called so they will just start
      off as true random is this range
   -> pbt will not automatically try and shrink */
#define pbt_rand_u(min, max) pbt_random_u(min, max, &pbt_private_test->rng)
#define pbt_rand_i(min, max) pbt_random_i(min, max, &pbt_private_test->rng)
#define pbt_rand_f(min, max) pbt_random_f(min, max, &pbt_private_test->rng)


/* =========================================================================
   Library Shrinkers
   ======================================================================*/

/* to run the property check from user_defined shrinkers
   if flag PBT_NO_GEN_BETWEEN_SHRINKING is set will
   just run the property without generating inbetween */
#define check_property pbt_run_check(pbt_private_test)

typedef struct
{
    union
    {
        f64 f;
        u64 u;
        i64 i;
    };
} PBT_Value;

typedef enum PBT_ENUM_BASE(u8)
{
    PBT_Elem_i64,
    PBT_Elem_i32,
    PBT_Elem_i16,
    PBT_Elem_i8,

    PBT_Elem_f64,
    PBT_Elem_f32,

    PBT_Elem_u64,
    PBT_Elem_u32,
    PBT_Elem_u16,
    PBT_Elem_u8,

    PBT_Elem_b8,
    PBT_Elem_Char,
    PBT_Elem_String,

    PBT_Elem_Void,

    PBT_Elem_Unknown,

    PBT_Elem_Count

}
PBT_Elem_Type;

const char* pbt_elem_str(PBT_Elem_Type type);

#define PBT_VALUE_STR_MAX 32
void pbt_value_print(PBT_Value val, PBT_Elem_Type type, char* tmp);


/* PBT_Collection_Shrinker
   -> is it automatically used after a failing case to shrink all the
      pbt_rng calls as much as possible, before handing over to any
      user defined shrinker
*/
PBT_Collection* pbt_collection_struct_init();
b8 pbt_collection_add_elem(PBT_Collection** collection, void* ptr, PBT_Elem_Type type, PBT_Value min_value);
void pbt_collection_print(PBT_Collection* collection);
void pbt_collection_free(PBT_Collection* collection);
// return value is shrink count
u64 pbt_shrinker_collection(PBT_Collection* collection, PBT_Test* test);


/* PBT_Array_Shrinker */
#define shrink_arr(arr, arr_len, size, out_len, shrinker_count) pbt_shrinker_array(arr, arr_len, size, out_len, pbt_private_test, shrinker_count)
void* pbt_shrinker_array(void** arr,        // array to be tested - restored upon exit
                         u64* arr_len,      // ptr to the length control of array - restored upon exit
                         u64 size,         // byte size of element size
                         u64* out_len,      // out length of shortest failure case
                         PBT_Test* test,
                         u64* shrinker_count_out); // if not null will += to shrinker_count
// return is a ptr to the array head of shortest failure case


/* Binary Search Tree Shrinker */
// firstly declare a PBT_BST_Context in you shrinker and then let the following function fill in the details
typedef i32 (*PBT_BST_Cmp)(void* search_key, void* check_key);
typedef struct PBT_BST_Context PBT_BST_Context;
b8 pbt_bst_set_context(PBT_BST_Context* context,
                       void** root,                                    // where the root node address is
                       void* left_ptr, void* right_ptr, void* key_ptr, // addresses of the pointer in the root slot
                       u64 size,                                       // size of the entire node
                       u64 count,                                      // node count on shrinker start
                       PBT_BST_Cmp cmp_func,                           /* generic compare function (should just take the pointers,
                                                                              cast them, then call your original cmp function) */
                       u64* node_count);                               // where node count of the bst is can be NULL if node count is not taken into account during the property check

// return value is shrink count
u64 pbt_shrinker_bst(PBT_BST_Context* ctx, PBT_Test* test);


#define pbt_elem_type(x) _Generic((x),   \
    u8:      PBT_Elem_u8,                   \
    u16:     PBT_Elem_u16,                  \
    u32:     PBT_Elem_u32,                  \
    u64:     PBT_Elem_u64,                  \
    i8:      PBT_Elem_i8,                   \
    i16:     PBT_Elem_i16,                  \
    i32:     PBT_Elem_i32,                  \
    i64:     PBT_Elem_i64,                  \
    f32:     PBT_Elem_f32,                  \
    f64:     PBT_Elem_f64,                  \
    char:    PBT_Elem_Char,                 \
    char*:   PBT_Elem_String,               \
    default: PBT_Elem_Unknown               \
)



#define add_State_Transition_(_transition, optional, ...) pbt_add_state_transition(pbt_private_test, (State_Transition_Holder){_transition, optional}, #_transition,  private_##_transition##_rng)

#define add_Transition_Gen_(_transition, optional, ...) pbt_add_transition_gen(pbt_private_test, state_gen, (State_Transition_Holder){_transition, optional})

#define Transition(...) add_Transition_Gen_(__VA_ARGS__, 0)

void pbt_add_goal(PBT_Test* test, void* goal_func);

void* pbt_new_sym_ref(PBT_Test* test, u64 handle, u64 size);
void* pbt_get_sym_ref(PBT_Test* test,  u64 handle);
void  pbt_remove_sym_ref(PBT_Test* test, u64 handle);

void pbt_global_ctx_init(PBT_Context* runner, u8 flags, const char* output_file);
void pbt_global_ctx_init_seed(PBT_Context* runner, u8 flags, u64 seed, const char* output_file);
void pbt_global_ctx_init_seed_stream(PBT_Context* runner, u8 flags, u64 seed, u64 stream, const char* output_file);

void pbt_add_rng(PBT_Test* test, u64 count, ...);
void pbt_gen_setup_print(const PBT_Generator_Info* gen);
void* pbt_get_tag(const PBT_Test* test, const char* tag);

PBT_Generator_Info* pbt_gen_setup_uint(PBT_Generator_type type, u64 min, u64 max, u8 size);
PBT_Generator_Info* pbt_gen_setup_int(PBT_Generator_type type, i64 min, i64 max, u8 size);
PBT_Generator_Info* pbt_gen_setup_flt(PBT_Generator_type type, f64 min, f64 max, u8 size);
PBT_Generator_Info* pbt_gen_setup_char(PBT_Char_Type type);
PBT_Generator_Info* pbt_gen_setup_str(u64 size, b8 printable);
PBT_Generator_Info* pbt_gen_setup_array(PBT_Generator_Info* gen, u64 count);
PBT_Generator_Info* pbt_gen_setup_buffer(u64 size);
PBT_Generator_Info* pbt_gen_struct(const char* name, u64 field_count, ...);

u64 pbt_random_u(u64 min, u64 max, Rng* rng);
i64 pbt_random_i(i64 min, i64 max, Rng* rng);
f64 pbt_random_f(f64 min, f64 max, Rng* rng);

PBT_Test* pbt_test_init(PBT_Testing_Type type);
void pbt_generator_pretty_print(const PBT_Generator_Info* setup, const PBT_Generator* gen);
void pbt_generator_simple_print(const PBT_Generator* gen);
void pbt_generator_get_value(const PBT_Generator_Info* setup, u8* row, u32* len, char* buffer);

void pbt_property_run(PBT_Test* test, Property_Test property, PBT_Label label_func, Prop_Shrinker shrinker, PBT_Print print, u64 test_count, u64 flags, const char* info);

typedef void (*State_Transition_Rng)(PBT_Test* test);

typedef struct
{
    State_Transition func;
    u8 percentage;
} State_Transition_Holder;

void pbt_add_state_transition(PBT_Test* test, State_Transition_Holder transition, const char* name, State_Transition_Rng rng);
void pbt_add_transition_gen(PBT_Test* test, State_Transition_Gen* state_gen, State_Transition_Holder state);
void pbt_add_state_setup(PBT_Test* test, State_SetUp setup, State_Transition_Rng rng, const char* setup_name);
void pbt_state_machine_run(PBT_Test* test, State_Gen gen, PBT_Print print, const u64 test_count, const u8 flags, const char* info);

#endif // PBT_LIB
#ifdef PBT_LIB_IMPLEMENTATION

#include <assert.h>
#include <time.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include <math.h>
#include <x86intrin.h>

#if defined(__linux__) || defined(__APPLE__)
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/random.h>
#include <fcntl.h>
#if defined(TEST_BUILD)
void* pbt_malloc_back_up(const u64 size)
{
    void* ptr = malloc(size);
    memset(ptr, 0, size);
    return ptr;
}

#define PBT_REQUEST_MEMORY(size) pbt_malloc_back_up(size)
#define PBT_FREE_MEMORY(ptr, size) free(ptr)
#else
#define PBT_REQUEST_MEMORY(size) mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0)
#define PBT_FREE_MEMORY(ptr, size) munmap(ptr, size)
#endif
#elif defined(_WIN32)
#include <windows.h>
#define _CRT_RAND_S
#define PBT_REQUEST_MEMORY(size) VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)
#define PBT_FREE_MEMORY(ptr, size) VirtualFree(ptr, 0, MEM_RELEASE)
#else

void* pbt_malloc_back_up(const u64 size)
{
    void* ptr = PBT_REQUEST_MEMORY(size);
    memset(ptr, 0, size);
    return ptr;
}

#define PBT_REQUEST_MEMORY(size) pbt_malloc_back_up(size)
#define PBT_FREE_MEMORY(ptr, size) PBT_FREE_MEMORY(ptr)
#endif


#define PBT_RED     "\033[31m"
#define PBT_YELLOW  "\033[33m"
#define PBT_BLUE  "\033[34m"
#define PBT_MAGENTA "\033[35m"
#define PBT_BGREEN  "\033[1;32m"
#define PBT_RESET   "\033[0m"
#define PBT_BKG_RED "\033[41m\033[1;37m"

#ifdef PBT_DEBUG_BUILD
#ifndef PBT_LOG
#define PBT_LOG
#endif
#define PBT_ERROR(fmt, ...) printf(PBT_RED "[PBT_ERROR] " fmt PBT_RESET, ##__VA_ARGS__); assert(0);
#else
#define PBT_ERROR(fmt, ...) printf(PBT_RED "[PBT_ERROR] " fmt PBT_RESET, ##__VA_ARGS__);
#endif

#define PBT_WARNING(fmt, ...) printf(PBT_YELLOW "[PBT_WARNING] " fmt PBT_RESET, ##__VA_ARGS__)

#ifdef PBT_LOG
static i32 global_log_fd;
#define LOG(fmt, ...) dprintf(global_log_fd, fmt, ##__VA_ARGS__);
#else
#define LOG(fmt, ...)
#endif

#define PERCENTAGE 100

/* PCG32 - single stream, seeded by one u64  */
typedef struct Rng
{
    u64 state;    //current RNG state
    u64 inc;      //stream selector, must be odd
} Rng;

typedef enum PBT_ENUM_BASE(u8)
{
    PBT_Error,
    PBT_Ready,
}
PBT_Context_State;

typedef struct PBT_Context
{
    u64 rng_count;
    u64 seed;
    u64 stream;
    Rng rng;

    PBT_Context_State state;
    u8 flags;

    FILE* file_ptr;

} PBT_Context;


/* Setting Up Context */
PBT_Context pbt_global_ctx = {0}; //the one and only definition; every other unit just sees `extern`

static u64 pbti_prng_os_seed(void)
{
    u64 seed;

#ifdef __linux__
    if (getrandom(&seed, sizeof(seed), 0) == (ssize_t)sizeof(seed))
        return seed;

#elif defined(__APPLE__)
    arc4random_buf(&seed, sizeof(value));
    return seed;

#elif defined(_WIN32)
    unsigned int hi, lo;
    if (rand_s(&hi) == 0 && rand_s(&lo) == 0)
        return ((u64)hi << 32) | lo;
#endif

    //fallback if the OS call is unavailable: mix a few weak sources through splitmix64's
    //avalanche step so the result is still well distributed, rather than using time(NULL) raw
    u64 x = (u64)time(NULL);
    x ^= (u64)(uintptr_t)&seed << 16; //stack address -> ASLR entropy
    x ^= (u64)clock() << 32;

    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static u32 pbti_rng_gen(Rng* rng);
#define PRNG_DEFAULT_STREAM 0xda3e39cb94b95bdbULL
static void pbti_rng_init_set_seed_stream(Rng* rng, u64 seed, u64 seq)
{
    rng->state = 0U;
    rng->inc = (seq << 1u) | 1u;   // force odd -> selects the stream
    pbti_rng_gen(rng);
    rng->state += seed;
    pbti_rng_gen(rng);
}

static void pbti_rng_init_set_seed(Rng* rng, u64 seed)
{
    pbti_rng_init_set_seed_stream(rng, seed, PRNG_DEFAULT_STREAM);
}

// for later if wanting to use multi-threading from one seed, but different sequences
// Rng workers[N];
// for (u64 i = 0; i < N; ++i)
// {
//     // same seed everywhere, different stream per worker
//     pbti_rng_init_set_seed_stream(&workers[i], master_seed, i);
// }

static Rng pbti_rng_init_rand_seed(u64* out_seed)
{
    Rng rng;

    const u64 seed = pbti_prng_os_seed();
    pbti_rng_init_set_seed(&rng, seed);
    *out_seed = seed;

    return rng;
}

static void pbti_open_output_file(const char* output_file)
{
    pbt_global_ctx.file_ptr = fopen(output_file, "a");

    if (pbt_global_ctx.file_ptr == NULL)
    {
        pbt_global_ctx.state = PBT_Error;
        printf(PBT_RED "PBT_ERROR: %s file couldn't be opened" PBT_RESET, output_file);
    }
}
#define PBT_DEFAULT_BOUNDRY_HIT_RATE 0.08f
static void pbti_set_global_runner(PBT_Context* runner, const u8 flags)
{
#ifdef PBT_LOG
    struct timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    struct tm* tm = localtime(&t.tv_sec);

    char tmp[64];
    snprintf(tmp, sizeof(tmp), "logs/pbt_%02d.%02d_%02d:%02d:%02d.log", tm->tm_mday, tm->tm_mon +1, tm->tm_hour, tm->tm_min, tm->tm_sec);
    global_log_fd = open(tmp, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (global_log_fd == -1)
    {
        PBT_ERROR("log unable to open");
    }
#endif

    memset(runner, 0, sizeof(PBT_Context));
    runner->flags = flags;
    runner->state = PBT_Ready;
}

void pbt_global_ctx_init(PBT_Context* runner, const u8 flags, const char* output_file)
{
    pbti_set_global_runner(runner, flags);
    runner->rng    = pbti_rng_init_rand_seed(&runner->seed);
    runner->stream = PRNG_DEFAULT_STREAM;

    if (output_file)
        pbti_open_output_file(output_file);
}


void pbt_global_ctx_init_seed(PBT_Context* runner, const u8 flags, const u64 seed, const char* output_file)
{
    pbti_set_global_runner(runner, flags);
    pbti_rng_init_set_seed(&runner->rng, seed);

    runner->seed   = seed;
    runner->stream = PRNG_DEFAULT_STREAM;

    if (output_file)
        pbti_open_output_file(output_file);
}

void pbt_global_ctx_init_seed_stream(PBT_Context* runner, const u8 flags, const u64 seed, const u64 stream, const char* output_file)
{
    pbti_set_global_runner(runner, flags);
    pbti_rng_init_set_seed_stream(&runner->rng, seed, stream);
    runner->stream = stream;
    runner->seed   = seed;

    if (output_file)
        pbti_open_output_file(output_file);
}


/* Random number gen */
static u32 pbti_rng_gen(Rng* rng)
{
    u64 oldstate = rng->state;
    rng->state = oldstate * 6364136223846793005ULL + rng->inc;

    //XSH-RR: xorshift high bits down, then rotate by top 5 bits
    u32 xorshifted = (u32)(((oldstate >> 18u) ^ oldstate) >> 27u);
    u32 rot = (u32)(oldstate >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((-rot) & 31u));
}


static u64 pbti_rng_gen_u64(Rng* rng)
{
    u64 hi = pbti_rng_gen(rng);
    u64 lo = pbti_rng_gen(rng);
    return (hi << 32) | lo;
}

static i32 pbti_rng_gen_i32(Rng* rng)
{
    return (i32)pbti_rng_gen(rng);
}

static i64 pbti_rng_gen_i64(Rng* rng)
{
    return (i64)pbti_rng_gen_u64(rng);
}

//Lemire's debiased bounded range, avoids the modulo-bias you get from `pbt_rng_gen_u32(rng) % range`
static u64 pbti_rng_gen_range_u64(Rng* rng, const u64 min, const u64 max)
{
    if (min >= max)
    {
        printf(PBT_RED "[PBT_ERROR] min(%lu) >= max (%lu)\n" PBT_RESET, min, max);
        assert(0);
        return min;
    }

    u64 range = max - min + 1u;
    if (range == 0u)
        return min + pbti_rng_gen_u64(rng);

    u64 threshold = (u64)(-range) % range;

    u64 r;
    do
    {
        r = pbti_rng_gen_u64(rng);
    }
    while (r < threshold);

    return min + (r % range);
}

static i64 pbti_rng_gen_range_i64(Rng* rng, const i64 min, const i64 max)
{
    if (min >= max)
    {
        printf(PBT_RED "[PBT_ERROR] min(%ld) >= max (%ld)\n" PBT_RESET, min, max);
        assert(0);
        return min;
    }

    //bias by flipping the sign bit: maps the full i64 domain onto u64 preserving order,
    //no overflow even for min == INT64_MIN (unlike abs(), which can't represent -INT64_MIN)
    const u64 umin = (u64)min ^ 0x8000000000000000ULL;
    const u64 umax = (u64)max ^ 0x8000000000000000ULL;

    const u64 ret = pbti_rng_gen_range_u64(rng, umin, umax);

    return (i64)(ret ^ 0x8000000000000000ULL);
}



#define MANTISSA_BITMASK
static f64 pbti_rng_gen_f64_decimal(Rng* rng)
{
    //top 53 bits of a u64 -> exact, uniform [0, 1), matches double's mantissa width
    u64 x = pbti_rng_gen_u64(rng) >> 11u;
    return (f64)x * (1.0 / 9007199254740992.0); // 1.0 / 2^53
}

static f64 pbti_rng_gen_f64(Rng* rng)
{
    u64 bits;
    f64 result;

    do
    {
        bits = pbti_rng_gen_u64(rng);
        memcpy(&result, &bits, sizeof(result));   // straight copying
    }
    while (isnan(result) || isinf(result));

    return result;
}

static f64 pbti_rng_gen_range_f64(Rng* rng, const f64 min, const f64 max)
{
    if (min >= max)
    {
        printf(PBT_RED "[PBT_ERROR] min(%0.12f) >= max (%0.12f)\n" PBT_RESET, min, max);
        return min;
    }

    return min + (max - min) * pbti_rng_gen_f64_decimal(rng);
}

static b8 pbti_rng_gen_bool(Rng* rng)
{
    return pbti_rng_gen(rng) & 1u;
}

static void pbti_rng_gen_fill_bytes(Rng* rng, void* buf, u64 size)
{
    u8* p = (u8*)buf;
    while (size >= sizeof(u64))
    {
        u64 v = pbti_rng_gen_u64(rng);
        memcpy(p, &v, sizeof(v));
        p += sizeof(v);
        size -= sizeof(v);
    }

    if (size > 0)
    {
        u64 v = pbti_rng_gen_u64(rng);
        memcpy(p, &v, size);
    }
}

static const char pbti_rng_gen_random_char(Rng* rng, const PBT_Char_Type type)
{
    char c;
    do
    {
        switch (type)
        {
        case PBT_Char_Printable:
            c = (char)pbti_rng_gen_range_u64(rng, 32, 126);
            break;
        case PBT_Char_Printable_With_Null:
        {
            u32 r = pbti_rng_gen_range_u64(rng, 0, 95);
            c = (r == 0)
                ? 0
                : (char)(r + 31);
            break;
        }
        case PBT_Char_All_Without_Null:
            c = (char)pbti_rng_gen_range_u64(rng, 1, 127);
            break;
        case PBT_Char_All:
            c = (char)pbti_rng_gen_range_u64(rng, 0, 127);
            break;
        default:
            assert(0);
        }
    }
    while (c == '\n');
    return c;
}

static const void pbti_rng_fill_string(Rng* rng, char* buffer, const u64 buffer_len, const b8 only_printable)
{
    u64 i = 0;
    while (i < buffer_len -1)
    {
        *buffer++ = pbti_rng_gen_random_char(rng, only_printable ? PBT_Char_Printable : PBT_Char_All_Without_Null);
        ++i;
    }
    *buffer = '\0';
}

u64 pbt_random_u(const u64 min, const u64 max, Rng* rng)
{
    if (min >= max)
        return min;
    return pbti_rng_gen_range_u64(rng, min, max);
}

i64 pbt_random_i(const i64 min, const i64 max, Rng* rng)
{
    if (min >= max)
        return min;
    return pbti_rng_gen_range_i64(rng, min, max);
}

f64 pbt_random_f(const f64 min, const f64 max, Rng* rng)
{
    if (min >= max)
        return min;
    return pbti_rng_gen_range_f64(rng, min, max);
}

static inline u64 pbti_distance_between_int(const i64 lower, const i64 upper)
{
    const u64 _lower = (u64)lower ^ (1ULL << 63);
    const u64 _upper = (u64)upper ^ (1ULL << 63);

    return _upper > _lower ? _upper - _lower : _lower - _upper;
}

static inline f64 pbti_distance_between_flt(const f64 lower, const f64 upper)
{
    // upper - lower can only exceed DBL_MAX when lower is negative and
    // upper is positive (opposite signs straddling zero) — same-signed
    // values can never subtract to something larger than the bigger one.
    if (lower < 0.0 && upper > 0.0 && upper > DBL_MAX + lower)
        return DBL_MAX;

    return upper - lower;
}

// normalized percentage
static inline u64 pbti_range_percent_uint(const u64 lower, const u64 upper, const f64 percent)
{
    return (upper - lower) *percent;
}
// normalized percentage
static inline u64 pbti_range_percent_int(const i64 lower, const i64 upper, const f64 percent)
{
    return pbti_distance_between_int(lower, upper) *percent;
}
// normalized percentage
static inline f64 pbti_range_percent_flt(const f64 lower, const f64 upper, const f64 percent)
{
    return pbti_distance_between_flt(lower, upper) *percent;
}

/***************************************************************
 HashMap!!
    generic hashmap that uses lightweight
    Fibonacci/multiplicative hash. scrambles the bits so the
    (mostly-zero, due to alignment) low bits of a pointer don't
    cause clustering.

 - automattically grows when capactiy is > 50% to keep efficiency
 - will automattically insert a header with searched key and
   slot state
 **************************************************************/
#define HASHMAP_DEFULT_INIT 0
typedef struct
{
    u32 count;
    u32 max;

    u32 log2;
    u32 slot_size;

    u8* array;
} HashMap;

typedef enum PBT_ENUM_BASE(u8)
{
    Hashmap_Empty,
    Hashmap_Occupied,
    Hashmap_Tombstone,
}
Hash_State;

typedef struct
{
    Hash_State state;
    u64 key;
} HashInfo;

static inline u32 pbti_next_pow2_log2(const u64 n)
{
    u32 log2 = 1;
    u64 size = 2;
    while (size < n)
    {
        size <<= 1;
        ++log2;
    }
    return log2;
}

/* if 0 will start at log_2 = 8 */
HashMap* pbt_hashMap_init(const u64 size, const u64 slots)
{
    const u32 log = slots == 0
                    ? 8
                    : pbti_next_pow2_log2(slots);


    HashMap* m = (HashMap*)PBT_REQUEST_MEMORY(sizeof(HashMap));

    m->log2      = log;
    m->slot_size = size +sizeof(HashInfo);
    m->max       = 1u << log;
    m->array     = (u8*)PBT_REQUEST_MEMORY(m->max *m->slot_size);

    return m;
}

void pbti_hashMap_destroy(HashMap* hashMap)
{
    assert(hashMap);
    PBT_FREE_MEMORY(hashMap->array, hashMap->slot_size *hashMap->max);
    PBT_FREE_MEMORY(hashMap, sizeof(HashMap));
}

#define FIB_HASH_CONST 0x9E3779B97F4A7C15ULL
static inline u32 pbti_hash(u64 hash_val, const u32 log2)
{
    hash_val *= FIB_HASH_CONST;
    return (u32)(hash_val >> (64 - log2));
}

static void* pbt_hashMap_insert(const u64 hash_val, HashMap* hashMap);
static void pbti_hashMap_grow(HashMap* hashMap)
{
    u8* old_arr         = hashMap->array;
    const u32 old_max   = hashMap->max;
    const u32 old_count = hashMap->count;

    hashMap->max   = (1u<<(++hashMap->log2));
    hashMap->array = (u8*)PBT_REQUEST_MEMORY(hashMap->max *hashMap->slot_size);
    hashMap->count ^= hashMap->count;

    for (u32 idx = 0; idx < old_max; ++idx)
    {
        HashInfo* slot = (HashInfo*)(old_arr + (hashMap->slot_size *idx));
        if (slot->state == Hashmap_Occupied)
        {
            void* s = pbt_hashMap_insert(slot->key, hashMap);
            assert(s);

            memcpy(s, (slot +1), hashMap->slot_size - sizeof(HashInfo));
        }

    }
    assert(old_count == hashMap->count);

    PBT_FREE_MEMORY(old_arr, hashMap->slot_size *old_max);
}

static void* pbt_hashMap_insert(const u64 key, HashMap* hashMap)
{
    if (hashMap->count > (hashMap->max >>1))
        pbti_hashMap_grow(hashMap);

    u32 idx = pbti_hash(key, hashMap->log2);

    for (u32 tries = 0; tries < hashMap->max; ++tries)
    {
        HashInfo* slot = (HashInfo*)(hashMap->array + (hashMap->slot_size *idx));
        if (slot->state != Hashmap_Occupied)
        {
            slot->state = Hashmap_Occupied;
            slot->key   = key;

            ++hashMap->count;
            return slot +1;
        }

        idx = (idx + 1) & (hashMap->max - 1);
    }

    assert(0);
    return NULL;
}

static void* pbt_hashMap_lookup(const u64 key, HashMap* hashMap)
{
    u32 idx = pbti_hash(key, hashMap->log2);

    for (u32 tries = 0; tries < hashMap->max; ++tries)
    {
        HashInfo* slot = (HashInfo*)(hashMap->array + (hashMap->slot_size *idx));
        if (slot->state == Hashmap_Occupied && slot->key == key)
            return slot +1;

        if (slot->state == Hashmap_Empty)
            break;

        idx = (idx + 1) & (hashMap->max - 1);
    }

    return NULL;
}

static b8 pbt_hashMap_delete(const u64 hash_val, HashMap* hashMap)
{
    u32 idx = pbti_hash(hash_val, hashMap->log2);

    for (u32 tries = 0; tries < hashMap->max; ++tries)
    {
        HashInfo* slot = (HashInfo*)(hashMap->array + (hashMap->slot_size * idx));

        if (slot->state == Hashmap_Empty)
            return false;

        if (slot->state == Hashmap_Occupied && slot->key == hash_val)
        {
            slot->state = Hashmap_Tombstone;
            --hashMap->count;
            return true;
        }

        idx = (idx + 1) & (hashMap->max - 1);
    }

    return false;
}

/***************************************************************
  Mini_Arena
 **************************************************************/

#define _1MiB (u64)(1024 *1024)

typedef struct Mini_Arena_Block
{
    u64 used;
    u8* buffer;
    struct Mini_Arena_Block* next;
} Mini_Arena_Block;

typedef struct
{
    u64 block_size;
    u64 total;
    Mini_Arena_Block* first;
    Mini_Arena_Block* current;
} Mini_Arena;


/* makes the block_size a 8byte aligned */
static inline u64 pbti_arenai_size_8byte_aligned(u64 block_size)
{
    return (block_size + 7) & ~(u64)7;
}

Mini_Arena* pbti_arena_init(u64 block_size)
{
    block_size = pbti_arenai_size_8byte_aligned(block_size);
    Mini_Arena* ptr = (Mini_Arena*)PBT_REQUEST_MEMORY(sizeof(Mini_Arena) + sizeof(Mini_Arena_Block) + block_size);

    ptr->block_size = block_size;
    ptr->current = ptr->first = (Mini_Arena_Block*)(ptr +1);
    ptr->first->buffer = (u8*)(ptr->first +1);

    return ptr;
}

static void pbti_arenai_destroy_blocks(Mini_Arena_Block* block, const u64 block_size)
{
    while (block != NULL)
    {
        void* ptr = block;
        block = block->next;

        PBT_FREE_MEMORY(ptr, sizeof(Mini_Arena_Block) +block_size);
    }
}

void pbti_arena_destroy(Mini_Arena* mini_arena)
{
    if (mini_arena->first != mini_arena->current)
        pbti_arenai_destroy_blocks(mini_arena->first->next, mini_arena->block_size); // send through the 2nd as the first is always coupled with the struct header

    PBT_FREE_MEMORY(mini_arena, sizeof(Mini_Arena) + sizeof(Mini_Arena_Block) + mini_arena->block_size);
}


/* fast init of a struct with mini_arena, allows one memory request for both struct and mini_arena
   - the Mini arena needs to be the first member of the struct
   - guarantees zeroed memory     */
void* pbti_arena_with_struct_init(const u64 struct_size, u64 block_size)
{
    block_size = pbti_arenai_size_8byte_aligned(block_size);
    Mini_Arena* ptr = (Mini_Arena*)PBT_REQUEST_MEMORY(struct_size + sizeof(Mini_Arena_Block) + block_size);

    ptr->block_size = block_size;

    ptr->current = ptr->first = (Mini_Arena_Block*)((u8*)ptr +struct_size);
    ptr->first->buffer = (u8*)(ptr->first +1);

    return ptr;
}

void pbti_arena_with_struct_destroy(void* struct_ptr, const u64 struct_size)
{
    Mini_Arena* mini_arena = (Mini_Arena*)struct_ptr;

    if (mini_arena->first != mini_arena->current)
        pbti_arenai_destroy_blocks(mini_arena->first->next, mini_arena->block_size); // send through the 2nd as the first is always coupled with the struct header

    PBT_FREE_MEMORY(mini_arena, struct_size + sizeof(Mini_Arena_Block) + mini_arena->block_size);
}

void pbti_arena_reset(Mini_Arena* mini_arena)
{
    if (mini_arena->first != mini_arena->current)
    {
        assert(mini_arena->first->next);
        pbti_arenai_destroy_blocks(mini_arena->first->next, mini_arena->block_size); // send through the 2nd as the first is always coupled with the struct header
        mini_arena->current = mini_arena->first;
        mini_arena->current->next = NULL;
    }

    assert(mini_arena->first == mini_arena->current);

    mini_arena->total = mini_arena->current->used = 0;
}

void* pbti_arena_request(Mini_Arena* mini_arena, const u64 size)
{
    const u64 aligned_size = pbti_arenai_size_8byte_aligned(size);

    if (aligned_size > mini_arena->block_size)
    {
        printf("\033[33m""[MINI_ARENA WARNING] requested memory %lu bigger then block size %lu\n""\033[0m", size, mini_arena->block_size);
        return NULL;
    }

    if (mini_arena->current->used + aligned_size > mini_arena->block_size)
    {
        Mini_Arena_Block* new_block = (Mini_Arena_Block*)PBT_REQUEST_MEMORY(sizeof(Mini_Arena_Block) +mini_arena->block_size);
        new_block->buffer = (u8*)(new_block +1);
        mini_arena->current->next   = new_block;
        mini_arena->current         = new_block;

    }

    void *ptr = mini_arena->current->buffer + mini_arena->current->used;
    mini_arena->current->used += aligned_size;

    mini_arena->total += aligned_size;

    return ptr;
}


#define PBT_MAX_PROP 20
typedef struct
{
    char tag[PBT_TAG_MAX_SIZE];
    PBT_Generator_Info* gen_info;
} PBT_Gen_Tag;

typedef struct
{
    PBT_Property_Test testing;

    Prop_Generator generator;
    Prop_Between between;
    Prop_After after;

    Property_Test property;

} __PBT_Property_Test;

typedef struct
{
    PBT_Model_Test testing;

    Model_Generator generator;
    Model_Between between;
    Model_After after;

    Model_CMP cmp;
    Model_Test property;

} __PBT_Model_Test;



typedef b8 (*SUT_Goal)(void* sut);

typedef struct
{
    u32 function_idx;
    u32 rng_count;
    u16* rng_idx;
} Step;

typedef struct
{
    Mini_Arena arena;
    u32 count;
    u32 max;
    u32 check_number;
    Step step[];
} Sequence;

#define FUNC_STR_MAX 64
typedef struct
{
    u32 rng_start_index;
    u32 rng_count;
    u8 percentage;

    State_Transition transition;
    const char* name;
} PBT_State_Function;

#define STATE_MACHINE_GEN_COUNT 100
#define PBT_MAX_API_CALLS 100
typedef struct
{
    PBT_Model_Test m_test;

    State_SetUp setup;
    const char* setup_name;
    u32 setup_rng_count;
    u8 transition_count;
    u8 sm_flags;
    u8 starting_thread, max_thread;

    State_Between between;
    State_After after;
    SUT_Goal goal;

    u32 percentage_blocks;

    u16* gen_index;
    Sequence* sequence;
    u32* function_map;
    State_Gen gen_func;

    PBT_Generator** gen;

    HashMap* sym_ref_hashMap;

    PBT_State_Function transition[PBT_MAX_API_CALLS];

} PBT_State_Machine;



typedef struct PBT_Test
{
    FILE* fp;
    u16 test_flags; // 0-7 are reserved for the runner flags, 8 - 15 for testing flags
    Rng rng;
    Mini_Arena* arena;

    PBT_Print print;
    PBT_Testing_Type type;
    PBT_Tag_Value* tag_value;

    const char* prop_name;
    const char* prop_Tested[PBT_MAX_PROP];
    char counter_example[PBT_STR_SIZE];
    union
    {
        __PBT_Model_Test* model_test;
        PBT_State_Machine* state_machine;
        __PBT_Property_Test* prop_test;
    };

    u32 tag_count;
    u32 tag_max;
    PBT_Gen_Tag gen_Tag[];
} PBT_Test;


PBT_Test* pbti_smm_test_copy(const PBT_Test* test)
{
    assert(test);
    if (pbt_global_ctx.state == PBT_Error)
    {
        printf(PBT_RED "[PBT_ERROR] global context's state is error\n" PBT_RESET);
        return NULL;
    }

    u64 size = sizeof(PBT_Test);
    switch (test->type)
    {
    case PBT_Testing_Property_Based:
        size += sizeof(__PBT_Property_Test);
        break;
    case PBT_Testing_Model_Based:
        size += sizeof(__PBT_Model_Test);
        break;
    case PBT_Testing_State_Machine:
        size += sizeof(PBT_State_Machine);
        break;

    }

    const u32 value_tag_count = (40960 - size) /sizeof(PBT_Gen_Tag); // starts with 10 pages of memory
    size += (sizeof(PBT_Gen_Tag) * value_tag_count);

    PBT_Test* cpy = (PBT_Test*)PBT_REQUEST_MEMORY(size);
    memcpy(cpy, test, size);

    // as the pointers are a union, only need to to one
    cpy->prop_test = (__PBT_Property_Test*)(&cpy->gen_Tag[cpy->tag_max]);

    return cpy;
}

PBT_Test* pbt_test_init(const PBT_Testing_Type type)
{
    if (pbt_global_ctx.state == PBT_Error)
    {
        printf(PBT_RED "[PBT_ERROR] global context's state is error\n" PBT_RESET);
        return NULL;
    }

    u64 size = sizeof(PBT_Test);
    switch (type)
    {
    case PBT_Testing_Property_Based:
        size += sizeof(__PBT_Property_Test);
        break;
    case PBT_Testing_Model_Based:
        size += sizeof(__PBT_Model_Test);
        break;
    case PBT_Testing_State_Machine:
        size += sizeof(PBT_State_Machine);
        break;

    }

    const u32 value_tag_count = (40960 - size) /sizeof(PBT_Gen_Tag); // starts with 10 pages of memory
    size += (sizeof(PBT_Gen_Tag) * value_tag_count);

    PBT_Test* test   = (PBT_Test*)PBT_REQUEST_MEMORY(size);
    test->rng        = pbt_global_ctx.rng;
    test->test_flags = pbt_global_ctx.flags;
    test->tag_max    = value_tag_count;
    test->type       = type;

    // as the pointers are a union, only need to to one
    test->prop_test = (__PBT_Property_Test*)(&test->gen_Tag[test->tag_max]);

    return test;
}

void pbti_free_generator_info(PBT_Generator_Info* info);

// frees just this PBT_Test struct's own memory - NOT the gen_info objects it
// points at, since those are shared (by pointer value) with every other copy
// pbti_smm_test_copy() produced. Use this for a worker/checker thread's own copy;
// use pbti_test_free() only for the one, original, sole-owning PBT_Test.
void pbti_test_free_copy(PBT_Test* test)
{
    const u64 size_type = test->type == PBT_Testing_Property_Based
                          ? sizeof(__PBT_Property_Test)
                          : test->type == PBT_Testing_Model_Based ? sizeof(__PBT_Model_Test) : sizeof(PBT_State_Machine);

    PBT_FREE_MEMORY(test, sizeof(PBT_Test) + size_type + (sizeof(PBT_Gen_Tag) *test->tag_max));
}

void pbti_test_free(PBT_Test* test)
{
    for (u32 i = 0; i < test->tag_count; ++i)
        pbti_free_generator_info(test->gen_Tag[i].gen_info);

    if (test->arena)
        pbti_arena_destroy(test->arena);

    pbti_test_free_copy(test);
}

void pbt_add_propName(PBT_Test* test, const char* prop)
{
    for (u8 i = 0; i < PBT_MAX_PROP; ++i)
    {
        if (test->prop_Tested[i] == NULL)
        {
            test->prop_Tested[i] = prop;
            return;
        }
        else if (test->prop_Tested[i] == prop)
            return;
    }
    printf(PBT_YELLOW "[PBT_Warning] more properties then going to keep track off\n" PBT_RESET);
}

typedef struct PBT_Tag
{
    const char* tag;
    void* info;
} PBT_Tag;

PBT_Tag pbt_tag(void* misc, const char* tag)
{
    return (PBT_Tag)
    {
        tag, misc
    };
}

typedef struct PBT_Generator_Info
{
    PBT_Generator_type type;
    PBT_Generator_type arr_type;
    u16 gen_count;

    union
    {
        u32 set_up_size; // head struct as the sizeof the complete setup_arr
        u32 offset;
    };

    u32 arr_count;
    u32 size;

    union
    {
        PBT_Value min;

        PBT_Char_Type char_type;
        b8 string_printable;
        char* struct_name;
    };
    union
    {
        PBT_Value max;

        u64 struct_fields_count; // for the head struct the total of all struct fields
        u64 str_max;
        u64 buffer_max;
    };
} PBT_Generator_Info;

void* pbt_get_tag(const PBT_Test* test, const char* tag)
{
    for (u32 i = 0; i < test->tag_count; ++i)
    {
        if (strncmp(test->gen_Tag[i].tag, tag, PBT_TAG_MAX_SIZE) == 0)
        {
            const PBT_Generator_Info* gen_info = test->gen_Tag[i].gen_info;
            const b8 is_string = gen_info->type == PBT_String ||
                                 (gen_info->type == PBT_Array && gen_info->arr_type == PBT_String);

            // unwrap it here so every caller can just use (char*)get_tag(...) on PBT_String and Array[Char] with Printable setting
            return is_string ? *(void**)test->tag_value[i].misc : test->tag_value[i].misc;
        }
    }

    printf(PBT_YELLOW "[PBT_WARNING] tag %s not found\n" PBT_RESET, tag);
    return NULL;
}

void pbt_add_rng(PBT_Test* test, const u64 count, ...)
{
    if (test->tag_count + count > test->tag_max)
    {
        assert(0);
    }

    va_list ap;
    va_start(ap, count);

    PBT_Tag rng_call;
    for (u64 i = 0; i < count; ++i)
    {
        rng_call = va_arg(ap, PBT_Tag);

        PBT_Gen_Tag* call = &test->gen_Tag[test->tag_count++];
        snprintf(call->tag, PBT_TAG_MAX_SIZE, "%s", rng_call.tag);
        call->gen_info = (PBT_Generator_Info*)rng_call.info;
    }

    va_end(ap);
}



void pbti_free_generator_info(PBT_Generator_Info* info)
{
    PBT_FREE_MEMORY(info, (info->type == PBT_Struct || (info->type == PBT_Array && info->arr_type == PBT_Struct)
                           ? info->set_up_size
                           : sizeof(PBT_Generator_Info)));
}

PBT_Generator_Info* pbt_gen_setup_uint(const PBT_Generator_type type, const u64 min, const u64 max, const u8 size)
{
    if (!(size == QWORD_SIZE || size == DWORD_SIZE || size == WORD_SIZE || size == BYTE_SIZE))
    {
        printf(PBT_RED "[PBT_ERROR] invalid size given to standard type generator, must be (1, 2, 4, 8) given: %hhu\n" PBT_RESET, size);
        return NULL;
    }
    else if (min >= max)
    {
        printf(PBT_RED "[PBT_ERROR] min(%lu) >= max(%lu)\n" PBT_RESET, min, max);
        return NULL;
    }

    PBT_Generator_Info* gen = (PBT_Generator_Info*)PBT_REQUEST_MEMORY(sizeof(PBT_Generator_Info));

    gen->type  = type;
    gen->size  = size;
    gen->max.u = max;
    gen->min.u = min;


    return gen;
}

PBT_Generator_Info* pbt_gen_setup_int(const PBT_Generator_type type, const i64 min, const i64 max, const u8 size)
{
    if (!(size == QWORD_SIZE || size == DWORD_SIZE || size == WORD_SIZE || size == BYTE_SIZE))
    {
        printf(PBT_RED "[PBT_ERROR] invalid size given to standard type generator, must be (1, 2, 4, 8) given: %hhu\n" PBT_RESET, size);
        return NULL;
    }
    else if (min >= max)
    {
        printf(PBT_RED "[PBT_ERROR] min(%ld) >= max(%ld)\n" PBT_RESET, min, max);
        return NULL;
    }


    PBT_Generator_Info* gen = (PBT_Generator_Info*)PBT_REQUEST_MEMORY(sizeof(PBT_Generator_Info));

    gen->type  = type;
    gen->size  = size;
    gen->max.i = max;
    gen->min.i = min;

    return gen;
}

PBT_Generator_Info* pbt_gen_setup_flt(const PBT_Generator_type type, const f64 min, const f64 max, const u8 size)
{
    if (!(size == QWORD_SIZE || size == DWORD_SIZE))
    {
        printf(PBT_RED "[PBT_ERROR] invalid size given to standard type generator, must be (4, 8) given: %hhu\n" PBT_RESET, size);
        return NULL;
    }
    else if (min >= max)
    {
        printf(PBT_RED "[PBT_ERROR] min(%0.12f) >= max(%0.12f)\n" PBT_RESET, min, max);
        return NULL;
    }


    PBT_Generator_Info* gen = (PBT_Generator_Info*)PBT_REQUEST_MEMORY(sizeof(PBT_Generator_Info));

    gen->type  = type;
    gen->size  = size;
    gen->max.f = max;
    gen->min.f = min;

    return gen;
}


PBT_Generator_Info* pbt_gen_setup_char(const PBT_Char_Type type)
{
    PBT_Generator_Info* gen = (PBT_Generator_Info*)PBT_REQUEST_MEMORY(sizeof(PBT_Generator_Info));
    gen->type      = PBT_Char;
    gen->char_type = type;
    gen->size      = BYTE_SIZE;


    return gen;
}

PBT_Generator_Info* pbt_gen_setup_str(const u64 size, const b8 printable)
{
    PBT_Generator_Info* gen = (PBT_Generator_Info*)PBT_REQUEST_MEMORY(sizeof(PBT_Generator_Info));
    gen->string_printable = printable;
    gen->type    = PBT_String;
    gen->str_max = size;

    gen->size = QWORD_SIZE;
    return gen;
}

PBT_Generator_Info* pbt_gen_setup_array(PBT_Generator_Info* gen, const u64 count)
{
    gen->arr_type   = gen->type;
    gen->type       = PBT_Array;
    gen->arr_count  = count;

    return gen;
}

PBT_Generator_Info* pbt_gen_setup_buffer(const u64 size)
{
    PBT_Generator_Info* gen = (PBT_Generator_Info*)PBT_REQUEST_MEMORY(sizeof(PBT_Generator_Info));
    gen->type       = PBT_Buffer;

    gen->buffer_max = size;
    gen->size = QWORD_SIZE;
    return gen;
}



static void pbti_build_inner_struct(PBT_Generator_Info* setup_buffer, PBT_Generator_Info* inner, u32* fields_added, u32* offset, u32* total_size, char** name_buffer, u8* strictest_member)
{
    PBT_Generator_Info* gen = &setup_buffer[(*fields_added)++];

    if (inner->type == PBT_Array && inner->arr_type == PBT_Struct)
    {
        gen->type      = PBT_Array;
        gen->arr_type  = PBT_Struct;
        gen->arr_count = inner->arr_count;
    }
    else
        gen->type = PBT_Struct;

    gen->struct_fields_count = inner->struct_fields_count;

    if (inner->struct_name)
    {
        const u32 name_len = strlen(inner->struct_name);
        strncpy(*name_buffer, inner->struct_name, name_len);
        gen->struct_name = *name_buffer;
        *name_buffer    += (name_len +2);
    }

    u32 offset_before = *offset;
    u32 consumed      = 0;
    while (consumed < gen->struct_fields_count)
    {
        PBT_Generator_Info* _field = &inner[consumed +1];

        if (_field->type == PBT_Struct || (_field->type == PBT_Array && _field->arr_type == PBT_Struct))
        {
            pbti_build_inner_struct(setup_buffer, _field, fields_added, offset, total_size, name_buffer, strictest_member);
            consumed += 1 + _field->struct_fields_count;
        }
        else
        {
            PBT_Generator_Info* field = &setup_buffer[(*fields_added)++];
            memcpy(field, _field, sizeof(PBT_Generator_Info));

            while (*offset % field->size != 0)
                ++(*offset);
            field->offset = *offset;
            *offset += (field->type == PBT_Array)
                       ? (field->size * field->arr_count)
                       : field->size;

            if (field->size > *strictest_member)
                *strictest_member = field->size;

            ++consumed;
        }
    }
    gen->size = *offset - offset_before;

    if (gen->type == PBT_Array)
        *offset = offset_before + gen->size * gen->arr_count;

    u32 next = 0;
    while ((gen +next)->type == PBT_Struct || ((gen +next)->type == PBT_Array && (gen +next)->arr_type == PBT_Struct))
        ++next;
    gen->offset = (gen +next)->offset;

    *total_size += gen->size;
}

// struct will be a buffer of PBT_Generator_Info* with a struct at the start
PBT_Generator_Info* pbt_gen_struct(const char* name, const u64 field_count, ...)
{
    va_list ap;
    va_start(ap, field_count);


    PBT_Generator_Info* set_up[field_count];

    u64 name_buffer_size = name ? strlen(name) +1 : 0;

    for (u64 i = 0; i < field_count; ++i)
        set_up[i] = va_arg(ap, PBT_Generator_Info*);

    va_end(ap);


    u32 total_fields = 0;
    for (u32 i = 0; i < field_count; ++i)
    {
        ++total_fields;
        if (set_up[i]->type == PBT_Struct || (set_up[i]->type == PBT_Array && set_up[i]->arr_type == PBT_Struct))
        {
            total_fields += set_up[i]->struct_fields_count;

            if (set_up[i]->struct_name)
                name_buffer_size += (strlen(set_up[i]->struct_name) +1);
        }
    }

    PBT_Generator_Info* gen = (PBT_Generator_Info*)PBT_REQUEST_MEMORY(sizeof(PBT_Generator_Info) *(total_fields +1) + sizeof(char) *name_buffer_size);
    char* name_buffer = (char*)(gen + total_fields +1);

    gen->set_up_size = sizeof(PBT_Generator_Info) *(total_fields +1) + sizeof(char) *name_buffer_size;

    if (name)
    {
        const u32 name_len = strlen(name);
        strncpy(name_buffer, name, name_len);

        gen->struct_name = name_buffer;
        name_buffer     += (name_len +2);
    }

    gen->type                = PBT_Struct;
    gen->struct_fields_count = total_fields;

    u32 fields_added = 1;
    u32 total_size   = 0;
    u32 offset       = 0;

    u8 strictest_member = 0;
    for (u32 i = 0; i < field_count; ++i)
    {
        if (set_up[i]->type == PBT_Struct || (set_up[i]->type == PBT_Array && set_up[i]->arr_type == PBT_Struct))
        {
            pbti_build_inner_struct(gen, set_up[i], &fields_added, &offset, &total_size, &name_buffer, &strictest_member);
            PBT_FREE_MEMORY(set_up[i], set_up[i]->set_up_size);
        }
        else
        {
            PBT_Generator_Info* field = &gen[fields_added++];
            memcpy(field, set_up[i], sizeof(PBT_Generator_Info));

            while (offset % field->size != 0)
                ++offset;
            field->offset = offset;
            offset += (field->type == PBT_Array)
                      ? (field->size * field->arr_count)
                      : field->size;

            if (field->size > strictest_member)
                strictest_member = field->size;

            PBT_FREE_MEMORY(set_up[i], sizeof(PBT_Generator_Info));
        }
    }
    while (offset % strictest_member != 0)
        ++offset;

    gen->size = offset;


    return gen;
}

static const char* const pbt_generator_type_name[] =
{
    "uint", "int", "flt", "bool", "char", "string", "array", "buffer", "struct"
};

static const char* const pbt_char_type_name[] =
{
    "printable", "printable_with_null", "all_without_null", "all"
};

static void pbti_gen_setup_print_r(const PBT_Generator_Info* arr, u32* index, u32 depth)
{
    const PBT_Generator_Info* gen = &arr[*index];
    ++(*index);

    for (u32 i = 0; i < depth; ++i)
        printf("    ");

    switch (gen->type)
    {
    case PBT_Uint:
        printf("%s [offset:%u size:%u] range [%lu, %lu]\n",
               pbt_generator_type_name[gen->type], gen->offset, gen->size, gen->min.u, gen->max.u);
        break;

    case PBT_Int:
        printf("%s [offset:%u size:%u] range [%ld, %ld]\n",
               pbt_generator_type_name[gen->type], gen->offset, gen->size, gen->min.i, gen->max.i);
        break;

    case PBT_Flt:
        printf("%s [offset:%u size:%u] range [%e, %e]\n",
               pbt_generator_type_name[gen->type], gen->offset, gen->size, gen->min.f, gen->max.f);
        break;

    case PBT_Bool:
        printf("%s [offset:%u size:%u]\n",
               pbt_generator_type_name[gen->type], gen->offset, gen->size);
        break;

    case PBT_Char:
        printf("%s [offset:%u size:%u] char_type:%s\n",
               pbt_generator_type_name[gen->type], gen->offset, gen->size, pbt_char_type_name[gen->char_type]);
        break;

    case PBT_String:
        printf("%s [offset:%u size:%u] max_len:%lu printable:%s\n",
               pbt_generator_type_name[gen->type], gen->offset, gen->size, gen->str_max,
               gen->string_printable ? "true" : "false");
        break;

    case PBT_Array:
    {
        char buf[64];
        switch (gen->arr_type)
        {
        case PBT_Uint:
            snprintf(buf, sizeof(buf), "range [%lu, %lu] ", gen->min.u, gen->max.u);
            break;

        case PBT_Int:
            snprintf(buf, sizeof(buf), "range [%ld, %ld] ", gen->min.i, gen->max.i);
            break;

        case PBT_Flt:
            snprintf(buf, sizeof(buf), "range [%e, %e] ", gen->min.f, gen->max.f);
            break;

        case PBT_Char:
            snprintf(buf, sizeof(buf), "char_type:%s ", pbt_char_type_name[gen->char_type]);
            break;

        case PBT_String:
            snprintf(buf, sizeof(buf), "max_len:%lu printable:%s ", gen->str_max,
                     gen->string_printable ? "true" : "false");
            break;

        case PBT_Buffer:
            snprintf(buf, sizeof(buf), "max:%lu ", gen->buffer_max);
            break;

        default:
            buf[0] = '\0';
            break;

        }
        if (depth == 0 && gen->arr_type == PBT_Struct)
        {
            printf("%s [offset:0 size:%u] elem_type:%s %scount:%u\n",
                   pbt_generator_type_name[gen->type], gen->size *gen->arr_count,
                   pbt_generator_type_name[gen->arr_type], buf[0] == '\0' ? "" : buf, gen->arr_count);

        }
        else
            printf("%s [offset:%u size:%u] elem_type:%s %scount:%u\n",
                   pbt_generator_type_name[gen->type], gen->offset, gen->size *gen->arr_count,
                   pbt_generator_type_name[gen->arr_type], buf[0] == '\0' ? "" : buf, gen->arr_count);
        if (gen->arr_type == PBT_Struct)
        {
            for (u32 i = 0; i < depth; ++i)
                printf("    ");
            goto print_struct_arr_label;
        }
        break;
    }

    case PBT_Buffer:
        printf("%s [offset:%u size:%u] max:%lu\n",
               pbt_generator_type_name[gen->type], gen->offset, gen->size, gen->buffer_max);
        break;

    case PBT_Struct:
    {
print_struct_arr_label:
        if (depth == 0)
            printf("%s %s [offset:0 size:%u] fields:%lu\n",
                   pbt_generator_type_name[gen->type], gen->struct_name ? gen->struct_name : "(anon)",
                   gen->size, gen->struct_fields_count);
        else
            printf("%s %s [offset:%u size:%u] fields:%lu\n",
                   pbt_generator_type_name[gen->type], gen->struct_name ? gen->struct_name : "(anon)",
                   gen->offset, gen->size, gen->struct_fields_count);

        u32 consumed = 0;
        while (consumed < gen->struct_fields_count)
        {
            const u32 index_before = *index;
            pbti_gen_setup_print_r(arr, index, depth +1);
            consumed += *index - index_before;
        }
    }
    break;

    default:
        printf("[PBT_ERROR] unknown PBT_Generator_type: %d\n", gen->type);
    }
}

void pbt_gen_setup_print(const PBT_Generator_Info* gen)
{
    if (!gen)
    {
        printf(PBT_YELLOW "[PBT_WARNING] PBT_Generator_Info: NULL\n" PBT_RESET);
        return;
    }

    u32 index = 0;
    pbti_gen_setup_print_r(gen, &index, 0);
}

// 10MiB
#define PBT_STR_BUF_SIZE (1024 *1024 *10)
typedef struct PBT_Generator
{
    u64 size;
    u32 count;
    PBT_Generator_type type;
    PBT_Generator_type arr_type;
    u16 elem_size;
    void* next_ptr;
    void* buffer; // where strings or buffers are generated are stored

    u8* gen_Buffer;
} PBT_Generator;


static inline f64 pbti_range_growth(const f64 percent)
{
    const f64 r = pow(1.3, percent -80);

    return (r > 100) ? 100 : r;
}
static inline u64 pbti_start_small(const f64 percent)
{
    return (percent /1.1) +3;
}

static inline u64 pbti_start_small2(const f64 percent)
{
    return (percent /0.2);
}

static inline void pbti_uint_gen(void* memory, PBT_Test* test, PBT_Generator_Info* info, const f64 count_percent)
{
    const u32 amount = info->type == PBT_Array
                       ? info->arr_count
                       : 1;

    u64 range;
    if (count_percent > 80.0f)
        range = pbti_range_percent_uint(info->min.u, info->max.u, pbti_range_growth(count_percent)/100);
    else if (count_percent >50.0f)
        range = pbti_start_small2(count_percent);
    else
        range = pbti_start_small(count_percent);
    if (range < 1)
        range = 1;

    // clamp range
    const u64 max_range = info->max.u -info->min.u;
    if (range > max_range)
        range = max_range;

    for (u32 i = 0; i < amount; ++i)
    {
        u64 val = pbti_rng_gen_range_u64(&test->rng, info->min.u, info->min.u + range);
        if (count_percent > 20.f && count_percent < 30.f)
        {
            switch (info->gen_count++)
            {
            case 0:
                val = info->max.u;
                break;
            case 1:
                val = info->max.u -1;
                break;
            case 2:
                if (range > 3 && info->min.u < info->max.u -3)
                    val = info->max.u -3;
                break;
            case 3:
                if (range > 5 && info->min.u < info->max.u -5)
                    val = info->max.u -5;
                break;


            default:
            {
                const u64 power_2 = pbt_random_u(0, 63, &test->rng);
                if (info->min.u < (1lu<<power_2) && info->max.u > (1lu<<power_2))
                    val = (1lu<<power_2);
            }
            }
        }

        switch (info->size)
        {
        case BYTE_SIZE:
        {
            u8* ptr = (u8*)memory +i;

            *(u8*)ptr = (u8)val;

        }
        break;

        case WORD_SIZE:
        {
            u16* ptr = (u16*)memory +i;

            *(u16*)ptr = (u16)val;
        }
        break;

        case DWORD_SIZE:
        {
            u32* ptr = (u32*)memory +i;

            *(u32*)ptr = (u32)val;
        }
        break;

        case QWORD_SIZE:
        {
            u64* ptr = (u64*)memory +i;

            *(u64*)ptr = val;
        }
        break;

        default:
            assert(0);
        }
    }
}

static inline void pbti_int_gen(void* memory, PBT_Test* test, PBT_Generator_Info* info, const f64 count_percent)
{
    const u32 amount = info->type == PBT_Array
                       ? info->arr_count
                       : 1;

    u64 range;
    if (count_percent > 80.0f)
        range = pbti_range_percent_int(info->min.i, info->max.i, pbti_range_growth(count_percent)/100);
    else if (count_percent > 50.0f)
        range = pbti_start_small2(count_percent);
    else
        range = pbti_start_small(count_percent);
    if (range < 1)
        range = 1;

    // clamp max_range
    const u64 max_range = pbti_distance_between_int(info->min.i, info->max.i);
    if (range > max_range)
        range = max_range;

    const u64 min = (info->min.i <= -(range>>1) && info->max.i >= (range>>1))
                    ? -(range>>1)
                    : info->min.i;

    for (u32 i = 0; i < amount; ++i)
    {
        i64 val = pbti_rng_gen_range_i64(&test->rng, min, min + range);
        if (count_percent > 20.f && count_percent < 30.f)
        {
            switch (info->gen_count++)
            {
            case 0:
                val = info->max.i;
                break;
            case 1:
                val = info->min.i;
                break;
            case 2:
                val = info->max.i -1;
                break;
            case 3:
                val = info->min.i +1;
                break;
            case 4:
                if (range > 3 && info->min.i < info->max.i -3)
                    val = info->max.i -3;
                break;
            case 5:
                if (range > 3 && info->min.i +3 < info->max.i)
                    val = info->min.i +3;
                break;


            default:
            {
                const u64 power_2 = pbt_random_u(0, 63, &test->rng);
                if (info->min.i < (1lu<<power_2) && info->max.i > (1lu<<power_2))
                    val = (1lu<<power_2);
            }
            }
        }

        switch (info->size)
        {
        case BYTE_SIZE:
        {
            i8* ptr = (i8*)memory + i;

            *(i8*)ptr = (i8)val;

        }
        break;

        case WORD_SIZE:
        {
            i16* ptr = (i16*)memory +i;

            *(i16*)ptr = (i16)val;
        }
        break;

        case DWORD_SIZE:
        {
            i32* ptr = (i32*)memory +i;

            *(i32*)ptr = (i32)val;
        }
        break;

        case QWORD_SIZE:
        {
            i64* ptr = (i64*)memory +i;

            *(i64*)ptr = val;
        }
        break;

        default:
            assert(0);
        }
    }
}
static inline void pbti_flt_gen(void* memory, PBT_Test* test, PBT_Generator_Info* info, const f64 count_percent)
{
    const u32 amount = info->type == PBT_Array
                       ? info->arr_count
                       : 1;

    f64 range;
    if (count_percent > 80.0f)
        range = pbti_range_percent_flt(info->min.f, info->max.f, pbti_range_growth(count_percent)/100);
    else if (count_percent > 50.0f)
        range = pbti_start_small2(count_percent);
    else
        range = pbti_start_small(count_percent);
    if (range < 1)
        range = 1;

    // clamp range
    const f64 max_range = pbti_distance_between_flt(info->min.f, info->max.f);
    if (range > max_range)
        range = max_range;

    const f64 min = (info->min.i <= -(range/2) && info->max.i >= (range/2))
                    ? -(range/2)
                    : info->min.i;

    for (u32 i = 0; i < amount; ++i)
    {
        f64 val = pbti_rng_gen_range_f64(&test->rng, min, min + range);
        if (count_percent > 20.f && count_percent < 30.f)
        {
            switch (info->gen_count++)
            {
            case 0:
                val = info->max.f;
                break;
            case 1:
                val = info->min.f;
                break;
            case 2:
                val = nextafter(info->max.f, -INFINITY);
                break;
            case 3:
                val = nextafter(info->min.f, INFINITY);
                break;
            case 4:
                val = nextafter(info->max.f, -INFINITY);
                val = nextafter(val, -INFINITY);
                break;
            case 5:
                val = nextafter(info->min.f, INFINITY);
                val = nextafter(val, INFINITY);
                break;
            case 6:
                if (range > 1)
                    val = info->max.f -1;
                break;
            case 7:
                if (range > 1)
                    val = info->min.f +1;
                break;

            default:
            {
                const u64 power_2 = pbt_random_u(0, 63, &test->rng);
                if (info->min.f < (1lu<<power_2) && info->max.f > (1lu<<power_2))
                    val = (1lu<<power_2);
            }
            }
        }
        switch (info->size)
        {

        case DWORD_SIZE:
        {
            f32* ptr = (f32*)memory +i;

            *(f32*)ptr = (f32)val;
        }
        break;

        case QWORD_SIZE:
        {
            f64* ptr = (f64*)memory +i;

            *(f64*)ptr = val;
        }
        break;

        default:
            assert(0);
        }
    }
}

static inline void pbti_bool_gen(void* memory, PBT_Test* test, const PBT_Generator_Info* info)
{
    const u32 amount = info->type == PBT_Array
                       ? info->arr_count
                       : 1;

    for (u32 i = 0; i < amount; ++i)
        *((b8*)memory + i) = pbti_rng_gen_bool(&test->rng);
}

static inline void pbti_char_gen(void* memory, PBT_Test* test, const PBT_Generator_Info* info)
{
    const u32 amount = info->type == PBT_Array
                       ? info->arr_count
                       : 1;

    for (u32 i = 0; i < amount; ++i)
        *((char*)memory + i) = pbti_rng_gen_random_char(&test->rng, info->char_type);

    // if array ending with null
    if (info->type == PBT_Array && info->char_type == PBT_Char_Printable_With_Null)
        *((char*)memory +(amount -1)) = '\0';
}

static inline void pbti_string_gen(PBT_Generator* gen, void* memory, PBT_Test* test, const PBT_Generator_Info* info)
{
    if (!gen->buffer)
        gen->next_ptr = gen->buffer = PBT_REQUEST_MEMORY(PBT_STR_BUF_SIZE);

    const u32 amount = info->type == PBT_Array
                       ? info->arr_count
                       : 1;

    for (u32 i = 0; i < amount; ++i)
    {
        char** str = (char**)memory +i;
        pbti_rng_fill_string(&test->rng, (char*)gen->next_ptr, info->str_max, info->string_printable);
        *str = (char*)gen->next_ptr;

        gen->next_ptr = (u8*)gen->next_ptr +info->str_max;
    }
}

static inline void pbti_buffer_gen(PBT_Generator* gen, void* memory, PBT_Test* test, const PBT_Generator_Info* info)
{
    if (!gen->buffer)
        gen->next_ptr = gen->buffer = PBT_REQUEST_MEMORY(PBT_STR_BUF_SIZE);

    const u32 amount = info->type == PBT_Array
                       ? info->arr_count
                       : 1;

    for (u32 i = 0; i < amount; ++i)
    {
        void** ptr = (void**)memory +i;
        pbti_rng_gen_fill_bytes(&test->rng, gen->next_ptr, info->buffer_max);
        *ptr = gen->next_ptr;

        gen->next_ptr = (u8*)gen->next_ptr +info->buffer_max;
    }
}

// generates a member, if struct_like then recurse down to each member
static void pbti_gen_member_r(PBT_Generator* gen, PBT_Test* test, const PBT_Generator_Info* setup,
                              u32* index, u8* row, u32 shift, const f64 percent)
{
    PBT_Generator_Info* info = (PBT_Generator_Info*)&setup[*index];
    ++(*index);

    if (info->type == PBT_Struct)
    {
        u32 consumed = 0;
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            pbti_gen_member_r(gen, test, setup, index, row, shift, percent);
            consumed += *index -before;
        }
        return;
    }

    if (info->type == PBT_Array && info->arr_type == PBT_Struct)
    {
        const u32 elem_fields = info->struct_fields_count;
        const u32 start       = *index;

        for (u32 arr_i = 0; arr_i < info->arr_count; ++arr_i)
        {
            u32 struct_idx = start;
            u32 consumed   = 0;
            while (consumed < elem_fields)
            {
                const u32 before = struct_idx;
                pbti_gen_member_r(gen, test, setup, &struct_idx, row, shift + (arr_i *info->size), percent);
                consumed += struct_idx -before;
            }
        }
        *index = start +elem_fields;   // consume the array_struct
        return;
    }

    const PBT_Generator_type type = info->type == PBT_Array ? info->arr_type : info->type;
    u8* memory = row +info->offset +shift;

    switch (type)
    {
    case PBT_Uint:
        pbti_uint_gen(memory, test, info, percent);
        break;
    case PBT_Int:
        pbti_int_gen(memory, test, info, percent);
        break;
    case PBT_Flt:
        pbti_flt_gen(memory, test, info, percent);
        break;

    case PBT_Bool:
        pbti_bool_gen(memory, test, info);
        break;

    case PBT_Char:
        pbti_char_gen(memory, test, info);
        break;
    case PBT_String:
        pbti_string_gen(gen, memory, test, info);
        break;

    case PBT_Buffer:
        pbti_buffer_gen(gen, memory, test, info);
        break;

    default:
        assert(0);
    }
}

static void pbti_sm_regenerate_rng(PBT_Test* test, PBT_Generator** generator_ptr)
{
    for (u32 generator = test->state_machine->setup_rng_count; generator < test->tag_count; generator++)
    {
        PBT_Generator* gen = generator_ptr[generator];
        PBT_Generator_Info* info = test->gen_Tag[generator].gen_info;

        const b8 struct_like = (info->type == PBT_Struct || (info->type == PBT_Array && info->arr_type == PBT_Struct));
        const u32 row_size   = info->size * (info->type == PBT_Array ? info->arr_count : 1);

        for (u32 i = 0; i < gen->count; ++i)
        {
            const f64 percent = ((f64)(i +1) /gen->count) *100;
            u8* row = gen->gen_Buffer + (u64)i *row_size;

            if (struct_like)
            {
                // setup[0] is the head slot; real fields start at setup[1]
                u32 index    = 1;
                u32 consumed = 0;
                while (consumed < info->struct_fields_count)
                {
                    const u32 before = index;
                    pbti_gen_member_r(gen, test, info, &index, row, 0, percent);
                    consumed += index -before;
                }
            }
            else
            {
                u32 index = 0;
                pbti_gen_member_r(gen, test, info, &index, row, 0, percent);
            }
        }
    }
}

PBT_Generator* pbti_generator(PBT_Test* test, const PBT_Generator_Info* setup, const u64 count)
{
    const b8 struct_like = (setup->type == PBT_Struct || (setup->type == PBT_Array && setup->arr_type == PBT_Struct));
    const u32 row_size   = setup->size * (setup->type == PBT_Array ? setup->arr_count : 1);

    PBT_Generator* gen = (PBT_Generator*)PBT_REQUEST_MEMORY(sizeof(PBT_Generator) + row_size *count);
    assert(gen);
    gen->size = sizeof(PBT_Generator) + row_size *count;

    gen->gen_Buffer = (u8*)(gen +1);

    gen->count     = count;
    gen->elem_size = row_size;
    gen->type      = setup->type;
    gen->arr_type  = setup->arr_type;

    for (u32 i = 0; i < count; ++i)
    {
        const f64 percent = ((f64)(i +1) /count) *100;
        u8* row = gen->gen_Buffer + (u64)i *row_size;

        if (struct_like)
        {
            // setup[0] is the head slot; real fields start at setup[1]
            u32 index    = 1;
            u32 consumed = 0;
            while (consumed < setup->struct_fields_count)
            {
                const u32 before = index;
                pbti_gen_member_r(gen, test, setup, &index, row, 0, percent);
                consumed += index -before;
            }
        }
        else
        {
            u32 index = 0;
            pbti_gen_member_r(gen, test, setup, &index, row, 0, percent);
        }
    }

    return gen;
}

static inline void pbti_destroy_gen(PBT_Generator* gen)
{
    if (gen->buffer)
        PBT_FREE_MEMORY(gen->buffer, PBT_STR_BUF_SIZE);
    PBT_FREE_MEMORY(gen, gen->size);
}

static void pbti_gen_print_padding(const u8* row, u32 from, u32 to, u32 depth, const b8 print_offset)
{
    if (to <= from)
        return;

    for (u32 i = 0; i < depth; ++i)
        printf("    ");

    if (print_offset)
        printf(PBT_BLUE "padding [offset:%u size:%u] bytes:" PBT_RESET, from, to -from);
    else
        printf(PBT_BLUE "padding bytes:" PBT_RESET);

    for (u32 i = from; i < to; ++i)
        printf(" %02x", row[i]);
    printf("\n");
}

static void pbti_gen_print_scalar(const PBT_Generator_Info* info, const u8* ptr)
{
    switch (info->type)
    {
    case PBT_Uint:
        switch (info->size)
        {
        case BYTE_SIZE:
            printf("%u", *(const u8*)ptr);
            break;
        case WORD_SIZE:
            printf("%u", *(const u16*)ptr);
            break;
        case DWORD_SIZE:
            printf("%u", *(const u32*)ptr);
            break;
        case QWORD_SIZE:
            printf("%lu", *(const u64*)ptr);
            break;
        }
        break;

    case PBT_Int:
        switch (info->size)
        {
        case BYTE_SIZE:
            printf("%d", *(const i8*)ptr);
            break;
        case WORD_SIZE:
            printf("%d", *(const i16*)ptr);
            break;
        case DWORD_SIZE:
            printf("%d", *(const i32*)ptr);
            break;
        case QWORD_SIZE:
            printf("%ld", *(const i64*)ptr);
            break;
        }
        break;

    case PBT_Flt:
        switch (info->size)
        {
        case DWORD_SIZE:
            printf("%#g", (f64)(*(const f32*)ptr));
            break;
        case QWORD_SIZE:
            printf("%#g", *(const f64*)ptr);
            break;
        }
        break;

    case PBT_Bool:
        printf("%s", *(const b8*)ptr ? "true" : "false");
        break;

    case PBT_Char:
    {
        const char c = *(const char*)ptr;
        if (c >= 32 && c < 127)
            printf("'%c'", c);
        else if (c == '\0')
            printf("'\\0'");
        else
            printf("'\\x%02x'", (u8)c);
    }
    break;

    case PBT_String:
    {
        char* const* str = (char* const*)ptr;
        printf("\"%s\"", *str ? *str : "(null)");
    }
    break;

    case PBT_Buffer:
        printf("<buffer %p>", *(void* const*)ptr);
        break;

    default:
        printf("?");
    }
}

// prints one PBT_Generator_Info entry's actual generated value(s), recursing into structs/arrays-of-structs.
// `shift` re-bases absolute offsets for the k-th repetition of an array-of-struct element.
static void pbti_gen_value_print_r(const PBT_Generator_Info* arr, u32* index, const u8* row, u32* cursor, u32 depth, u32 shift, const b8 print_offset)
{
    const PBT_Generator_Info* info = &arr[*index];
    ++(*index);

    // depth 0's own `offset` field aliases `set_up_size` (the flat buffer's byte size), not a real offset
    const u32 abs_offset = (depth == 0) ? 0 : info->offset +shift;

    if (info->type != PBT_Struct)
        pbti_gen_print_padding(row, *cursor, abs_offset, depth, print_offset);

    for (u32 i = 0; i < depth; ++i)
        printf("    ");

    switch (info->type)
    {
    case PBT_Uint:
    case PBT_Int:
    case PBT_Flt:
    case PBT_Bool:
    case PBT_Char:
    case PBT_String:
    case PBT_Buffer:
        if (print_offset)
            printf("%s [offset:%u size:%u] = ", pbt_generator_type_name[info->type], abs_offset, info->size);
        else
            printf("%s = ", pbt_generator_type_name[info->type]);
        pbti_gen_print_scalar(info, row +abs_offset);
        printf("\n");
        *cursor = abs_offset +info->size;
        break;

    case PBT_Array:
        if (info->arr_type == PBT_Struct)
        {
            if (print_offset)
                printf("array [offset:%u size:%u] elem_type:struct count:%u\n",
                       abs_offset, info->size *info->arr_count, info->arr_count);
            else
                printf("array elem_type:struct count:%u\n", info->arr_count);

            const u32 elem_fields = info->struct_fields_count;
            const u32 sub_start   = *index;

            for (u32 e = 0; e < info->arr_count; ++e)
            {
                for (u32 i = 0; i < depth +1; ++i)
                    printf("    ");
                printf("[%u]\n", e);

                u32 local_index  = sub_start;
                u32 local_cursor = abs_offset +e *info->size;
                u32 consumed     = 0;
                while (consumed < elem_fields)
                {
                    const u32 before = local_index;
                    pbti_gen_value_print_r(arr, &local_index, row, &local_cursor, depth +2, shift +e *info->size, print_offset);
                    consumed += local_index -before;
                }
                pbti_gen_print_padding(row, local_cursor, abs_offset +(e +1) *info->size, depth +2, print_offset);
            }
            *index = sub_start +elem_fields;   // consumed once, regardless of arr_count
        }
        else
        {
            if (print_offset)
                printf("array [offset:%u size:%u] elem_type:%s count:%u\n",
                       abs_offset, info->size *info->arr_count, pbt_generator_type_name[info->arr_type], info->arr_count);
            else
                printf("array elem_type:%s count:%u\n", pbt_generator_type_name[info->arr_type], info->arr_count);

            PBT_Generator_Info elem = *info;
            elem.type = info->arr_type;

            for (u32 e = 0; e < info->arr_count; ++e)
            {
                for (u32 i = 0; i < depth +1; ++i)
                    printf("    ");
                printf("[%u] = ", e);
                pbti_gen_print_scalar(&elem, row +abs_offset +e *info->size);
                printf("\n");
            }
        }
        *cursor = abs_offset +info->size *info->arr_count;
        break;

    case PBT_Struct:
    {
        if (print_offset)
            printf("struct %s [offset:%u size:%u]\n",
                   info->struct_name ? info->struct_name : "(anon)", abs_offset, info->size);
        else
            printf("struct %s\n", info->struct_name ? info->struct_name : "(anon)");


        u32 consumed     = 0;
        u32 local_cursor = abs_offset;
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            pbti_gen_value_print_r(arr, index, row, &local_cursor, depth +1, shift, print_offset);
            consumed += *index -before;
        }
        pbti_gen_print_padding(row, local_cursor, abs_offset +info->size, depth +1, print_offset);
        *cursor = abs_offset +info->size;
        break;
    }

    default:
        printf("[PBT_ERROR] unknown PBT_Generator_type: %d\n", info->type);
    }
}

void pbt_generator_pretty_print(const PBT_Generator_Info* setup, const PBT_Generator* gen)
{
    if (!gen || !setup)
    {
        printf(PBT_YELLOW "[PBT_WARNING] pbt_generator_pretty_print: NULL\n" PBT_RESET);
        return;
    }

    const b8 print_offset = pbt_global_ctx.flags & PBT_PRINT_OFFSET_AND_SIZE;

    for (u32 i = 0; i < gen->count; ++i)
    {
        printf("[%u]\n", i);

        const u8* row = gen->gen_Buffer +(u64)i *gen->elem_size;
        u32 index  = 0;
        u32 cursor = 0;

        pbti_gen_value_print_r(setup, &index, row, &cursor, 0, 0, print_offset);
        pbti_gen_print_padding(row, cursor, gen->elem_size, 1, print_offset);
    }
}

void pbti_generator_pretty_print_single_gen(const PBT_Generator_Info* setup, u8* row)
{
    if (!row || !setup)
    {
        printf(PBT_YELLOW "[PBT_WARNING] pbt_generator_pretty_print: NULL\n" PBT_RESET);
        return;
    }

    const b8 print_offset = pbt_global_ctx.flags & PBT_PRINT_OFFSET_AND_SIZE;

    u32 index  = 0;
    u32 cursor = 0;

    pbti_gen_value_print_r(setup, &index, row, &cursor, 0, 0, print_offset);
    pbti_gen_print_padding(row, cursor, setup->size, 1, print_offset);
}

#define MAX_ARG_STR 4096
static void pbti_gen_get_scalar(const PBT_Generator_Info* info, const u8* ptr, u32* len, char* buffer)
{
    switch (info->type)
    {
    case PBT_Uint:
        switch (info->size)
        {
        case BYTE_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%u", *(const u8*)ptr);
            break;
        case WORD_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%u", *(const u16*)ptr);
            break;
        case DWORD_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%u", *(const u32*)ptr);
            break;
        case QWORD_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%lu", *(const u64*)ptr);
            break;
        }
        break;

    case PBT_Int:
        switch (info->size)
        {
        case BYTE_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%d", *(const i8*)ptr);
            break;
        case WORD_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%d", *(const i16*)ptr);
            break;
        case DWORD_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%d", *(const i32*)ptr);
            break;
        case QWORD_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%ld", *(const i64*)ptr);
            break;
        }
        break;

    case PBT_Flt:
        switch (info->size)
        {
        case DWORD_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%#g", (f64)(*(const f32*)ptr));
            break;
        case QWORD_SIZE:
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%#g", *(const f64*)ptr);
            break;
        }
        break;

    case PBT_Bool:
        *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%s", *(const b8*)ptr ? "true" : "false");
        break;

    case PBT_Char:
    {
        const char c = *(const char*)ptr;
        if (c >= 32 && c < 127)
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "'%c'", c);
        else if (c == '\0')
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "'\\0'");
        else
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "'\\x%02x'", (u8)c);
    }
    break;

    case PBT_String:
    {
        char* const* str = (char* const*)ptr;
        *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "\"%s\"", *str ? *str : "(null)");
    }
    break;

    case PBT_Buffer:
        *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "<buffer %p>", *(void* const*)ptr);
        break;

    default:
        *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "?");
    }
}

static void pbti_gen_get_padding(const u8* row, u32 from, u32 to, u32 depth, const b8 print_offset, u32* len, char* buffer)
{
    if (to <= from)
        return;


    if (print_offset)
    {
        u32 count = 0;
        for (u32 i = from; i < to; ++i)
            ++count;

        *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "u8[%u] (padding)", count);
    }

}

static void pbti_gen_get_value_r(const PBT_Generator_Info* arr, u32* index, const u8* row, u32* cursor, u32 depth, u32 shift, const b8 print_offset, u32* len, char* buffer)
{
    const PBT_Generator_Info* info = &arr[*index];
    ++(*index);

    // depth 0's own `offset` field aliases `set_up_size` (the flat buffer's byte size), not a real offset
    const u32 abs_offset = (depth == 0) ? 0 : info->offset +shift;

    if (info->type != PBT_Struct)
        pbti_gen_get_padding(row, *cursor, abs_offset, depth, print_offset, len, buffer);

    switch (info->type)
    {
    case PBT_Uint:
    case PBT_Int:
    case PBT_Flt:
    case PBT_Bool:
    case PBT_Char:
    case PBT_String:
    case PBT_Buffer:
        pbti_gen_get_scalar(info, row +abs_offset, len, buffer);
        *cursor = abs_offset +info->size;
        break;

    case PBT_Array:
        if (info->arr_type == PBT_Struct)
        {
            const u32 elem_fields = info->struct_fields_count;
            const u32 sub_start   = *index;

            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "[" );
            for (u32 e = 0; e < info->arr_count; ++e)
            {
                *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "{" );

                u32 local_index  = sub_start;
                u32 local_cursor = abs_offset +e *info->size;
                u32 consumed     = 0;
                while (consumed < elem_fields)
                {
                    const u32 before = local_index;
                    pbti_gen_get_value_r(arr, &local_index, row, &local_cursor, depth +2, shift +e *info->size, print_offset, len, buffer);
                    consumed += local_index -before;

                    *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%s", consumed < info->struct_fields_count ? "," : "");
                }
                pbti_gen_get_padding(row, local_cursor, abs_offset +(e +1) *info->size, depth +2, print_offset, len, buffer);
                *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "}%s", e +1 == info->arr_count ? "" : ",");
            }
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "]");
            *index = sub_start +elem_fields;   // consumed once, regardless of arr_count
        }
        else
        {
            PBT_Generator_Info elem = *info;
            elem.type = info->arr_type;

            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "[" );
            for (u32 e = 0; e < info->arr_count; ++e)
            {
                for (u32 i = 0; i < depth +1; ++i)
                {
                    pbti_gen_get_scalar(&elem, row +abs_offset +e *info->size, len, buffer);
                }
                *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%s", e +1 == info->arr_count ? "" : ",");
            }
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "]" );
        }
        *cursor = abs_offset +info->size *info->arr_count;
        break;

    case PBT_Struct:
    {
        u32 consumed     = 0;
        u32 local_cursor = abs_offset;

        *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "{" );
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            pbti_gen_get_value_r(arr, index, row, &local_cursor, depth +1, shift, print_offset, len, buffer);
            consumed += *index -before;
            *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "%s", consumed < info->struct_fields_count ? "," : "");
        }
        pbti_gen_get_padding(row, local_cursor, abs_offset +info->size, depth +1, print_offset, len, buffer);

        *len += snprintf(buffer +*len, MAX_ARG_STR - *len,  "}" );
        while (consumed < info->struct_fields_count)
            *cursor = abs_offset +info->size;
        break;
    }

    default:
        printf("[PBT_ERROR] unknown PBT_Generator_type: %d\n", info->type);
    }
}

void pbt_generator_get_value(const PBT_Generator_Info* setup, u8* slot, u32* len, char* buffer)
{
    if (!slot || !setup)
    {
        printf(PBT_YELLOW "[PBT_WARNING] pbt_generator_pretty_print: NULL\n" PBT_RESET);
        return;
    }

    const b8 print_offset = pbt_global_ctx.flags & PBT_PRINT_OFFSET_AND_SIZE;

    u32 index  = 0;
    u32 cursor = 0;

    pbti_gen_get_value_r(setup, &index, slot, &cursor, 0, 0, print_offset, len, buffer);
    pbti_gen_get_padding(slot, cursor, setup->size, 1, print_offset, len, buffer);
}

void pbt_generator_simple_print(const PBT_Generator* gen)
{
    void* ptr = gen->gen_Buffer;

    for (u64 i = 0; i < gen->count; ++i)
    {

        switch (gen->type)
        {
        case PBT_Uint:
            switch (gen->elem_size)
            {
            case BYTE_SIZE:
                printf("%u", *(const u8*)ptr);
                break;
            case WORD_SIZE:
                printf("%u", *(const u16*)ptr);
                break;
            case DWORD_SIZE:
                printf("%u", *(const u32*)ptr);
                break;
            case QWORD_SIZE:
                printf("%lu", *(const u64*)ptr);
                break;
            }
            break;

        case PBT_Int:
            switch (gen->elem_size)
            {
            case BYTE_SIZE:
                printf("%d", *(const i8*)ptr);
                break;
            case WORD_SIZE:
                printf("%d", *(const i16*)ptr);
                break;
            case DWORD_SIZE:
                printf("%d", *(const i32*)ptr);
                break;
            case QWORD_SIZE:
                printf("%ld", *(const i64*)ptr);
                break;
            }
            break;

        case PBT_Flt:
            switch (gen->elem_size)
            {
            case DWORD_SIZE:
                printf("%e", (f64)(*(const f32*)ptr));
                break;
            case QWORD_SIZE:
                printf("%e", *(const f64*)ptr);
                break;
            }
            break;

        case PBT_Bool:
            printf("%s", *(const b8*)ptr ? "true" : "false");
            break;

        case PBT_Char:
        {
            const char c = *(const char*)ptr;
            if (c >= 32 && c < 127)
                printf("'%c'", c);
            else if (c == '\0')
                printf("'\\0'");
            else
                printf("'\\x%02x'", (u8)c);
        }
        break;

        case PBT_String:
        {
            char* const* str = (char* const*)ptr;
            printf("\"%s\"", *str ? *str : "(null)");
        }
        break;

        case PBT_Buffer:
            printf("<buffer %p>", *(void* const*)ptr);
            break;

        default:
            printf("?");
        }
        printf("\n");
        ptr = (u8*)ptr + gen->elem_size;
    }

}

static const char* const pbt_elem_type_name[] =
{
    "i64", "i32", "i16", "i8",
    "f64", "f32",
    "u64", "u32", "u16", "u8",
    "b8", "char", "string"
};

const char* pbt_elem_str(const PBT_Elem_Type type)
{
    if (type >= PBT_Elem_Count)
        return "unknown";

    return pbt_elem_type_name[type];
}

void pbt_value_print(const PBT_Value val, const PBT_Elem_Type type, char* tmp)
{
    switch (type)
    {
    case PBT_Elem_i64:
    case PBT_Elem_i32:
    case PBT_Elem_i16:
    case PBT_Elem_i8:
        snprintf(tmp, PBT_VALUE_STR_MAX, "%ld", val.i);
        break;

    case PBT_Elem_f64:
        snprintf(tmp, PBT_VALUE_STR_MAX, "%0.12f", val.f);
        break;
    case PBT_Elem_f32:
        snprintf(tmp, PBT_VALUE_STR_MAX, "%0.4f", val.f);
        break;

    case PBT_Elem_u64:
    case PBT_Elem_u32:
    case PBT_Elem_u16:
    case PBT_Elem_u8:
        snprintf(tmp, PBT_VALUE_STR_MAX, "%lu", val.u);
        break;

    case PBT_Elem_b8:
        snprintf(tmp, PBT_VALUE_STR_MAX, "%s", val.u ? "true" : "false");
        break;

    case PBT_Elem_Char:
        snprintf(tmp, PBT_VALUE_STR_MAX, "'%c'", (char)val.u);
        break;

    case PBT_Elem_String:
        snprintf(tmp, PBT_VALUE_STR_MAX, "(string)");
        break;

    default:
        snprintf(tmp, PBT_VALUE_STR_MAX, "?");
    }
}

const u8 pbt_table_elem_sizes[] =
{
    sizeof(i64), sizeof(i32), sizeof(i16), sizeof(i8),
    sizeof(f64), sizeof(f32),
    sizeof(u64), sizeof(u32), sizeof(u16), sizeof(u8),
    sizeof(b8),  sizeof(char), sizeof(char*)
};

enum
{
    PBT_ELEMENT_NEG_CHECK_DONE = (1<<0),
    PBT_ELEMENT_SHRUNK_ZERO    = (1<<1),

    PBT_DECIMAL_SCRUBBED = (1<<2),

    PBT_ELEMENT_CHAR_ANY       = (1<<3)
};

typedef struct
{
    PBT_Elem_Type type;
    u8 size;
    u8 flags;

    /* value to shrink towards, takes into account if user has set a minimum > 0
       if minimum is <= 0, shrinker checks the negative space, and if all fails
       then is set to 0, otherwise abholds the users minimum */
    PBT_Value upper;
    PBT_Value lower;
    PBT_Value last_fail;
} PBT_Element;



/* Collection Shrinker Implementation */
typedef struct PBT_Collection
{
    void** ptr;              // array of ptrs to the elems
    PBT_Element* elem;       // array of elems to be shrunk
    u16 elem_count;
    u16 elem_max;
} PBT_Collection;

#define PBT_COLLECTION_STARTING_ELEM ((4096 -sizeof(PBT_Collection)) / (sizeof(PBT_Element) +sizeof(void*))) // ~one page of memory
PBT_Collection* pbt_collection_struct_init()
{
    PBT_Collection* c = (PBT_Collection*)PBT_REQUEST_MEMORY(sizeof(PBT_Collection) + ((sizeof(PBT_Element) + sizeof(void*)) *PBT_COLLECTION_STARTING_ELEM));
    c->elem = (PBT_Element*)(c +1);
    c->ptr  = (void**)(c->elem + PBT_COLLECTION_STARTING_ELEM);

    c->elem_max = PBT_COLLECTION_STARTING_ELEM;

    return c;
}

void pbt_collection_free(PBT_Collection* collection)
{
    PBT_FREE_MEMORY(collection, sizeof(PBT_Collection) + (sizeof(PBT_Element) + sizeof(void*)) *collection->elem_max);
}

void pbt_collection_print(PBT_Collection* collection)
{
    printf("\nCollection (%p)\n", collection);
    if (!collection->elem_count)
    {
        printf("is empty with space for %hu elem's\n\n", collection->elem_max);
        return;
    }
    else
        printf("contains %hu elems with space for %hu elem's\n", collection->elem_count, collection->elem_max);

    for (u64 i = 0; i < collection->elem_count; ++i)
        printf("\t%lu. ptr: %p -> %s\n", i +1, collection->ptr[i], pbt_elem_str(collection->elem[i].type));

    printf("\n");
}

#define PBT_CHAR_MIN ' '
b8 pbt_collection_add_elem(PBT_Collection** collection, void* ptr, const PBT_Elem_Type type, PBT_Value min_value)
{
    PBT_Collection* c = *collection;
    if (c->elem_count == c->elem_max)
    {
        PBT_Collection* n = (PBT_Collection*)PBT_REQUEST_MEMORY(sizeof(PBT_Collection) + (sizeof(PBT_Element) + sizeof(void*)) *(c->elem_max<<1));

        n->elem = (PBT_Element*)(n +1);
        n->ptr  = (void**)(n->elem + (c->elem_max<<1));

        n->elem_count = c->elem_count;
        n->elem_max   = (c->elem_max<<1);

        memcpy(n->elem, c->elem, sizeof(PBT_Element) *c->elem_count);
        memcpy(n->ptr, c->ptr, sizeof(void*) *c->elem_count);

        PBT_FREE_MEMORY(c, sizeof(PBT_Collection) + (sizeof(PBT_Element) + sizeof(void*)) *c->elem_max);
        *collection = c = n;
    }
    c->ptr[c->elem_count] = ptr;


    PBT_Element* e = &c->elem[c->elem_count++];

    e->size = pbt_table_elem_sizes[type];
    e->type = type;

    memcpy(&e->lower, &min_value, sizeof(PBT_Value));

    switch (type)
    {
    case PBT_Elem_i32:
        e->last_fail.i= e->upper.i = *(i32*)ptr;
        break;
    case PBT_Elem_i16:
        e->last_fail.i= e->upper.i = *(i16*)ptr;
        break;
    case PBT_Elem_i8:
        e->last_fail.i= e->upper.i = *(i8*)ptr;
        break;

    case PBT_Elem_u32:
        e->last_fail.u = e->upper.u = *(u32*)ptr;
        break;
    case PBT_Elem_u16:
        e->last_fail.u = e->upper.u = *(u16*)ptr;
        break;
    case PBT_Elem_u8:
        e->last_fail.u = e->upper.u = *(u8*)ptr;
        break;

    case PBT_Elem_b8:
        e->last_fail.u = e->upper.u = *(b8*)ptr;
        break;

    case PBT_Elem_Char:
        e->last_fail.u = e->upper.u = *(char*)ptr;
        break;

    case PBT_Elem_i64:
    case PBT_Elem_f64:
    case PBT_Elem_u64:
        memcpy(&e->last_fail, ptr, sizeof(u64));
        memcpy(&e->upper, ptr, sizeof(u64));
        break;

    case PBT_Elem_f32:
    {
        __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(*(f32*)ptr));
        e->last_fail.f = _mm_cvtss_f32(vf);
        e->upper.f = e->last_fail.f;
    }
    break;

    case PBT_Elem_String:
        break;

    default:
        printf(PBT_RED "ERROR: PBT_Element unknown\n" PBT_RESET);
        assert(0);
    }

    return true;
}

static void pbti_build_collection_r(PBT_Collection** c, PBT_Generator_Info* arr, u32* index, const u8* arg, const u32 arr_offset)
{
    const PBT_Generator_Info* info = &arr[*index];
    ++(*index);

    switch (info->type)
    {
    case PBT_Uint:
        switch (info->size)
        {
        case QWORD_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_u64, info->min);
            break;
        case DWORD_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_u32, info->min);
            break;
        case WORD_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_u16, info->min);
            break;
        case BYTE_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_u8, info->min);
            break;
        default:
            assert(0);
        }
        break;

    case PBT_Int:
        switch (info->size)
        {
        case QWORD_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_i64, info->min);
            break;
        case DWORD_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_i32, info->min);
            break;
        case WORD_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_i16, info->min);
            break;
        case BYTE_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_i8, info->min);
            break;
        default:
            assert(0);
        }
        break;

    case PBT_Flt:
        switch (info->size)
        {
        case QWORD_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_f64, info->min);
            break;
        case DWORD_SIZE:
            pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_f32, info->min);
            break;
        default:
            assert(0);
        }
        break;


    case PBT_Bool:
        pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_b8, info->min);
        break;
    case PBT_Char:
        pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_Char, (PBT_Value)
        {
            0
        });
        break;
    case PBT_String:
        pbt_collection_add_elem(c, (void*)(arg + info->offset +arr_offset), PBT_Elem_String, (PBT_Value)
        {
            0
        });
        break;

    case PBT_Buffer:
        break;


    case PBT_Array:
        if (info->arr_type == PBT_Struct)
        {
            const u32 elem_fields = info->struct_fields_count;
            const u32 sub_start   = *index;

            for (u32 e = 0; e < info->arr_count; ++e)
            {
                u32 local_index  = sub_start;
                u32 consumed     = 0;
                while (consumed < elem_fields)
                {
                    const u32 before = local_index;
                    pbti_build_collection_r(c, arr, &local_index, arg, arr_offset +e *info->size);
                    consumed += local_index -before;
                }
            }
            *index = sub_start +elem_fields;   // consumed once, regardless of arr_count
        }
        else
        {
            PBT_Generator_Info elem = *info;
            elem.type = info->arr_type;

            for (u32 e = 0; e < info->arr_count; ++e)
            {
                u32 local_index = 0;
                pbti_build_collection_r(c, &elem, &local_index, arg, arr_offset + e *info->size);
            }
        }
        break;

    case PBT_Struct:
    {
        u32 consumed     = 0;
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            pbti_build_collection_r(c, arr, index, arg, arr_offset);
            consumed += *index -before;
        }
        break;
    }

    default:
        assert(0);
    }
}



#define FLT_PERCISION 0.00001f
#define DBL_PERCISION 0.0000000001f

#define MAX_CANDIDATE 6
typedef struct
{
    u8 candidate_count;
    PBT_Value candidate[MAX_CANDIDATE];
} PBT_Candidate_List;

enum
{
    PBT_Candidate_50_Percent,
    PBT_Candidate_75_Percent,
    PBT_Candidate_90_Percent,
    PBT_Candidate_Upper_Min5,
    PBT_Candidate_Upper_Min2,
    PBT_Candidate_Upper_Min1,
};
enum
{
    PBT_Neg_Abs_Min,
    PBT_Neg_50,
    PBT_Neg_25,
    PBT_Neg_Min10,
    PBT_Neg_Min1,
    PBT_Zero,
};
static inline i64 pbti_i64_percentage_point(const i64 lower, const i64 upper, const u8 percent)
{
    u64 _lower = (u64)lower ^ (1ULL << 63);
    u64 _upper = (u64)upper ^ (1ULL << 63);

    u64 urange = _upper - _lower;
    u64 offset = (u64)(((__uint128_t)urange * (100 - percent)) / 100);

    u64 umid = _upper - offset;

    return (i64)(umid ^ (1ULL << 63));
}

static inline u64 pbti_u64_percentage_point(const u64 lower, const u64 upper, const u8 percent)
{
    u64 range = upper - lower;
    u64 offset = (u64)(((__uint128_t)range * (100 - percent)) / 100);

    return upper - offset;
}

static inline f64 pbti_f64_percentage_point(const f64 lower, const f64 upper, const u8 percent)
{
    const f64 half_range = upper / 2.0 - lower / 2.0;
    return upper - half_range * ((100 - percent) / 50.0);
}

static inline PBT_Candidate_List pbti_int_candidate_gen(const PBT_Element* info)
{
    assert(info->flags & PBT_ELEMENT_NEG_CHECK_DONE);

    PBT_Candidate_List list = {0};
    if (info->lower.i == info->upper.i)
        return list;

    u64 range = pbti_distance_between_int(info->lower.i, info->upper.i);
    if (range < MAX_CANDIDATE +1)
    {
        i64 candidate = info->lower.i;
        while (candidate < info->upper.i)
            list.candidate[list.candidate_count++].i = candidate++;
    }
    else
    {
        for (u8 i = 0; i < MAX_CANDIDATE; ++i)
        {
            switch (i)
            {
            case PBT_Candidate_50_Percent:
                list.candidate[i].i = pbti_i64_percentage_point(info->lower.i, info->upper.i, 50);
                break;
            case PBT_Candidate_75_Percent:
                list.candidate[i].i = pbti_i64_percentage_point(info->lower.i, info->upper.i, 75);
                break;
            case PBT_Candidate_90_Percent:
                list.candidate[i].i = pbti_i64_percentage_point(info->lower.i, info->upper.i, 90);
                break;
            case PBT_Candidate_Upper_Min5:
                list.candidate[i].i = info->upper.i -5;
                break;
            case PBT_Candidate_Upper_Min2:
                list.candidate[i].i = info->upper.i -2;
                break;
            case PBT_Candidate_Upper_Min1:
                list.candidate[i].i = info->upper.i -1;
                break;
            }
        }
        list.candidate_count = MAX_CANDIDATE;
    }

    return list;
}

static inline PBT_Candidate_List pbti_int_canidate_gen_neg_check(const PBT_Element* info)
{
    PBT_Candidate_List list = {0};
    assert(!(info->flags & PBT_ELEMENT_NEG_CHECK_DONE || info->flags & PBT_ELEMENT_SHRUNK_ZERO));

    for (u8 i = 0; i < MAX_CANDIDATE; ++i)
    {
        switch (i)
        {
        case PBT_Neg_Abs_Min:
            list.candidate[i].i = info->lower.i;
            break;
        case PBT_Neg_50:
            list.candidate[i].i = info->lower.i <= 0 ? pbti_i64_percentage_point(info->lower.i, 0, 50) : info->lower.i;
            break;
        case PBT_Neg_25:
            list.candidate[i].i = info->lower.i <= 0 ? pbti_i64_percentage_point(info->lower.i, 0, 25) : info->lower.i;
            break;
        case PBT_Neg_Min10:
            list.candidate[i].i = info->lower.i <= -10 ? -10 : info->lower.i;
            break;
        case PBT_Neg_Min1:
            list.candidate[i].i = info->lower.i <= -1 ? -1 : info->lower.i;
            break;
        case PBT_Zero:
            list.candidate[i].i = info->lower.i <= 0 ? 0 : info->lower.i;
            break;
        }
    }
    list.candidate_count = MAX_CANDIDATE;
    return list;
}

static inline PBT_Candidate_List pbti_uint_canidate_gen(const PBT_Element* info)
{
    PBT_Candidate_List list = {0};
    if (info->lower.u == info->upper.u)
        return list;

    const u64 range = info->upper.u - info->lower.u;
    if (range < MAX_CANDIDATE +1)
    {
        u64 candidate = info->lower.u;
        while (candidate < info->upper.u)
            list.candidate[list.candidate_count++].u = candidate++;
    }
    else
    {
        for (u8 i = 0; i < MAX_CANDIDATE; ++i)
        {
            switch (i)
            {
            case PBT_Candidate_50_Percent:
                list.candidate[i].u = pbti_u64_percentage_point(info->lower.u, info->upper.u, 50);
                break;
            case PBT_Candidate_75_Percent:
                list.candidate[i].u = pbti_u64_percentage_point(info->lower.u, info->upper.u, 75);
                break;
            case PBT_Candidate_90_Percent:
                list.candidate[i].u = pbti_u64_percentage_point(info->lower.u, info->upper.u, 90);
                break;
            case PBT_Candidate_Upper_Min5:
                list.candidate[i].u = info->upper.u -5;
                break;
            case PBT_Candidate_Upper_Min2:
                list.candidate[i].u = info->upper.u -2;
                break;
            case PBT_Candidate_Upper_Min1:
                list.candidate[i].u = info->upper.u -1;
                break;
            }
        }
        list.candidate_count = MAX_CANDIDATE;
    }

    return list;
}

static inline PBT_Candidate_List pbti_flts_canidate_gen(const PBT_Element* info)
{
    assert(info->flags & PBT_ELEMENT_NEG_CHECK_DONE);

    PBT_Candidate_List list = {0};
    if (info->lower.f == info->upper.f)
        return list;

    // printf("%0.12f, %0.12f, %0.12f\n", info->lower.f, info->upper.f, info->last_fail.f);
    const f64 range = pbti_distance_between_flt(info->lower.f, info->upper.f);
    if (range < MAX_CANDIDATE +1)
    {
        f64 candidate = info->lower.f +1.0f; // done first to check if range is < 1.0f
        while (candidate < info->upper.f)
        {
            list.candidate[list.candidate_count++].f = candidate;
            candidate += 1.0f;
        }
    }
    else
    {
        for (u8 i = 0; i < MAX_CANDIDATE; ++i)
        {
            switch (i)
            {
            case PBT_Candidate_50_Percent:
                list.candidate[i].f = pbti_f64_percentage_point(info->lower.f, info->upper.f, 50);
                break;
            case PBT_Candidate_75_Percent:
                list.candidate[i].f = pbti_f64_percentage_point(info->lower.f, info->upper.f, 75);
                break;
            case PBT_Candidate_90_Percent:
                list.candidate[i].f = pbti_f64_percentage_point(info->lower.f, info->upper.f, 90);
                break;
            case PBT_Candidate_Upper_Min5:
                list.candidate[i].f = info->upper.f - 5.0f;
                break;
            case PBT_Candidate_Upper_Min2:
                list.candidate[i].f = info->upper.f - 2.0f;
                break;
            case PBT_Candidate_Upper_Min1:
                list.candidate[i].f = info->upper.f - 1.0f;
                break;
            }

        }
        list.candidate_count = MAX_CANDIDATE;
    }

    return list;
}

static inline PBT_Candidate_List pbti_flt_canidate_gen_neg_check(const PBT_Element* info)
{
    PBT_Candidate_List list = {0};
    assert(!(info->flags & PBT_ELEMENT_NEG_CHECK_DONE || info->flags & PBT_ELEMENT_SHRUNK_ZERO));

    for (u8 i = 0; i < MAX_CANDIDATE; ++i)
    {
        switch (i)
        {
        case PBT_Neg_Abs_Min:
            list.candidate[i].f = info->lower.f;
            break;
        case PBT_Neg_50:
            list.candidate[i].f = info->lower.f <= 0 ? pbti_f64_percentage_point(info->lower.f, 0, 50) : info->lower.f;
            break;
        case PBT_Neg_25:
            list.candidate[i].f = info->lower.f <= 0 ? pbti_f64_percentage_point(info->lower.f, 0, 25) : info->lower.f;
            break;
        case PBT_Neg_Min10:
            list.candidate[i].f = info->lower.f <= -10.0f ? -10.0f : info->lower.f;
            break;
        case PBT_Neg_Min1:
            list.candidate[i].f = info->lower.f <= -1.0f ? -1.0f : info->lower.f;
            break;
        case PBT_Zero:
            list.candidate[i].f = info->lower.f <= 0.0f ? 0.0f : info->lower.f;
            break;
        }
    }
    list.candidate_count = MAX_CANDIDATE;
    return list;
}


enum PBT_ENUM_BASE(u8)
{
    Decimal_Finding_Up,
    Decimal_Finding_Down
};

enum
{
    PBT_LIB_SELF_CALL = (1<<8),
    PBT_USER_NO_GEN   = (1<<9),

    PBT_BUILDING_MIN_FAILURE_SEQ = (1<<10) // allows INFO to be printed on the final run of the sequence
};

enum Sequence_Replay_Flags
{
    SEQUENCE_CHANGEABLE = (1<<0), /* allows for the reply to change the sequence if
                                    Ret_Pre_Cond_Failed || Ret_Rng_Reroll are hit.
                                    Note: does not reroll the rng, as this would
                                          potential mess up late step calls
                                          just explores other transition and rng/index
                                          combinations */

    SEQUENCE_STEPS_CHECK = (1<<1), /* checks the steps_on* to a buffer of bool's to allow
                                      allow for turn off individual steps */

    TRY_TURNOFF_STEPS     = (1<<2), /* allows sequence replayer to turn off any steps that fail
                                       their pre-condition */

    SEQUECNE_PRETTY_PRINT = (1<<7)
};
enum Sequence_Replay_Return PBT_ENUM_BASE(u8)
{
    Sequence_Passed,
    Sequence_Failed,
    Sequence_Invalid,
};

static u8 pbti_sequence_replay(PBT_Test* test, PBT_State_Machine* sm, Sequence* sequence, const u8 flags, b8* steps_on);
static Sequence* pbti_sequence_cpy(Sequence* sequence);
static inline void pbti_sequence_destroy(Sequence* sequence);
b8 pbt_run_check(PBT_Test* test)
{
    b8 passed = true;
    switch (test->type)
    {
    case PBT_Testing_Property_Based:
    {
        __PBT_Property_Test* t = test->prop_test;
        if (t->generator && !(test->test_flags & PBT_USER_NO_GEN))
        {
            t->generator(test, &t->testing);
            if (!t->testing.test && t->testing.structure)
                t->testing.test = t->testing.structure;
        }
        else
            t->testing.test = test->tag_value[0].misc;


        t->property(test, t->testing.test, &passed);

        if (t->between && !(test->test_flags & PBT_USER_NO_GEN))
            t->between(&t->testing);

    }
    return passed;

    case PBT_Testing_Model_Based:
    {
        __PBT_Model_Test* t = test->model_test;

        if (!(test->test_flags & PBT_USER_NO_GEN))
            t->generator(test, &t->testing);

        t->property(test, &t->testing, &passed);

        if (t->between && !(test->test_flags & PBT_USER_NO_GEN))
            t->between(&t->testing);

    }
    return passed;

    case PBT_Testing_State_Machine:
    {
        PBT_State_Machine* sm = test->state_machine;
        /* for the shrinking test, make a cpy of the sequence
           and if it also fails replace it with the saved sequence */

        Sequence* cpy = pbti_sequence_cpy(sm->sequence);
        if (pbti_sequence_replay(test, sm, cpy, SEQUENCE_CHANGEABLE, NULL) == Sequence_Failed)
        {
            pbti_sequence_destroy(sm->sequence);
            sm->sequence = cpy;

            passed = false;
        }
        else
            pbti_sequence_destroy(cpy);

    }
    return passed;

    default:
        assert(0);
    }
}


u64 pbt_shrinker_collection(PBT_Collection* collection, PBT_Test* test)
{
    if (!collection->elem_count)
    {
        printf("WARNING: PBT_Collection_Info has no elements\n");
        return 0;
    }
    const b8 self_call = (test->test_flags & PBT_LIB_SELF_CALL)
                         ? true
                         : false;


    const b8 printing = test->fp && test->print && test->test_flags & PBT_SHRINK_TRACE
                        ? true
                        : false;

    void** pTest;
    PBT_Print print;
    if (printing)
    {
        pTest = &test->prop_test->testing.test;
        print = test->print;
        fprintf(test->fp, "starting collection shrink\n");
        print(test, *pTest, test->fp);
    }

    b8 strings = false;

    PBT_Element* elem  = collection->elem;

    PBT_Candidate_List group_try_list[collection->elem_count];

    enum Collection_Shrinker_State PBT_ENUM_BASE(u8)
    {
        A_Then_B_Shriking,
        Together_Neg_Test,
        Together_Shrinker,
        Collection_Shrinking_Complete
    };
    u8 state = A_Then_B_Shriking;

    u64 shrinker_count = 0;

    while (state != Collection_Shrinking_Complete)
    {
        if (state > A_Then_B_Shriking && collection->elem_count == 1)
            goto fast_end_label;

        b8 new_min_found = true;

        while (new_min_found)
        {
            new_min_found   = false;

            b8 together_shrink_candidate = false;

            if (shrinker_count > 10000 && self_call)
            {
                printf(PBT_YELLOW "[PBT_WARNING] auto shrinking ended early > 10000 shrinks\n" PBT_RESET);
                goto fast_end_label;
            }

            for (u64 i = 0; i < collection->elem_count && !new_min_found && state != Together_Neg_Test; ++i)
            {
                switch (elem[i].type)
                {
                case PBT_Elem_i64:
                case PBT_Elem_i32:
                case PBT_Elem_i16:
                case PBT_Elem_i8:
                {
                    if (!(elem[i].flags & PBT_ELEMENT_NEG_CHECK_DONE))
                    {
                        PBT_Candidate_List try_list = pbti_int_canidate_gen_neg_check(&elem[i]);
                        b8 neg_passed = false;
                        u8 count      = 0;

                        while (!neg_passed && count < MAX_CANDIDATE)
                        {
                            memcpy(collection->ptr[i], &try_list.candidate[count].i, elem[i].size);

                            if (printing)
                                print(test, *pTest, test->fp);

                            if (pbt_run_check(test))
                                neg_passed = true;
                            else
                                ++count;
                        }
                        ++shrinker_count;

                        if (neg_passed)
                        {
                            elem[i].lower.i = try_list.candidate[count].i;
                            if((elem[i].lower.i > elem[i].upper.i))
                                elem->lower.i = elem[i].upper.i;
                        }
                        else
                        {
                            elem[i].flags      |= (PBT_ELEMENT_SHRUNK_ZERO | PBT_ELEMENT_NEG_CHECK_DONE);
                            // the whole negative-through-zero probe range also reproduces the
                            // failure, so settle on the last (closest-to-zero) candidate tried -
                            // it's already clamped to the declared min for a positive-only range
                            // (PBT_Zero case in pbti_int_canidate_gen_neg_check), unlike elem[i].lower
                            // which never narrows away from the original declared min on its own
                            elem[i].last_fail.i = elem[i].upper.i = try_list.candidate[MAX_CANDIDATE -1].i;
                            memcpy(collection->ptr[i], &elem[i].last_fail.i, elem[i].size);

                            new_min_found = true;
                            break;
                        }
                        elem[i].flags |= PBT_ELEMENT_NEG_CHECK_DONE;
                    }
                    if (elem[i].flags & PBT_ELEMENT_SHRUNK_ZERO)
                    {
                        if (state == Together_Shrinker)
                            group_try_list[i].candidate_count = 0;
                        break;
                    }
                    if (state == Together_Shrinker)
                    {
                        group_try_list[i] = pbti_int_candidate_gen(&elem[i]);
                        if (group_try_list[i].candidate_count > 0)
                            together_shrink_candidate = true;
                        break;
                    }

                    PBT_Candidate_List try_list = pbti_int_candidate_gen(&elem[i]);

                    u8 count = 0;

                    while (!new_min_found && count < try_list.candidate_count)
                    {
                        memcpy(collection->ptr[i], &try_list.candidate[count].i, elem[i].size);

                        if (printing)
                            print(test, *pTest, test->fp);

                        if (!pbt_run_check(test))
                        {
                            elem[i].last_fail.i = elem[i].upper.i = try_list.candidate[count].i;

                            new_min_found = true;

                            ++shrinker_count;
                        }
                        else
                            elem[i].lower.i = try_list.candidate[count].i;

                        ++count;
                    }
                    if (!new_min_found)
                        memcpy(collection->ptr[i], &elem[i].last_fail.i, elem[i].size);
                }
                break;

                case PBT_Elem_u64:
                case PBT_Elem_u32:
                case PBT_Elem_u16:
                case PBT_Elem_u8:

                case PBT_Elem_Char:
                {
                    if (state == Together_Shrinker)
                    {
                        group_try_list[i] = pbti_uint_canidate_gen(&elem[i]);
                        if (group_try_list[i].candidate_count > 0)
                            together_shrink_candidate = true;
                        break;
                    }

                    PBT_Candidate_List try_list = pbti_uint_canidate_gen(&elem[i]);

                    u8 count = 0;

                    while (!new_min_found && count < try_list.candidate_count)
                    {
                        memcpy(collection->ptr[i], &try_list.candidate[count].u, elem[i].size);

                        if (printing)
                            print(test, *pTest, test->fp);

                        if (!pbt_run_check(test))
                        {
                            elem[i].last_fail.u = elem[i].upper.u = try_list.candidate[count].u;

                            new_min_found = true;
                            ++shrinker_count;
                        }
                        else
                            elem[i].lower.u = try_list.candidate[count].u;

                        ++count;
                    }
                    if (!new_min_found)
                        memcpy(collection->ptr[i], &elem[i].last_fail.u, elem[i].size);
                    else if (elem[i].type == PBT_Elem_Char && new_min_found && (char)elem[i].lower.u == ' ')
                    {
                        const char a = '*';
                        memcpy(collection->ptr[i], &a, sizeof(char));
                        if (!pbt_run_check(test))
                        {
                            elem[i].last_fail.u = elem[i].upper.u = elem[i].lower.u = a;
                            elem[i].flags |= PBT_ELEMENT_CHAR_ANY;
                            ++shrinker_count;
                        }
                        else
                            memcpy(collection->ptr[i], &elem[i].last_fail.u, sizeof(char));
                    }
                }
                break;

                case PBT_Elem_f32:
                case PBT_Elem_f64:
                {
                    // printf("upper:%0.12f, lower:%0.12f, lasst:%0.12f\n", elem[0].lower.f,  elem[0].upper.f, elem[0].last_fail.f);
                    if (!(elem[i].flags & PBT_ELEMENT_NEG_CHECK_DONE))
                    {

                        PBT_Candidate_List try_list = pbti_flt_canidate_gen_neg_check(&elem[i]);
                        b8 neg_passed = false;
                        u8 count      = 0;

                        while (!neg_passed && count < MAX_CANDIDATE)
                        {
                            if (elem[i].type == PBT_Elem_f32)
                            {
                                f32* ptr = (f32*)collection->ptr[i];
                                __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(try_list.candidate[count].f));
                                *ptr = _mm_cvtss_f32(vf);
                            }
                            else
                                memcpy(collection->ptr[i], &try_list.candidate[count].f, elem[i].size);

                            if (printing)
                                print(test, *pTest, test->fp);

                            if (pbt_run_check(test))
                                neg_passed = true;
                            else
                                ++count;
                        }
                        ++shrinker_count;

                        if (neg_passed)
                            elem[i].lower.f = try_list.candidate[count].f;
                        else
                        {
                            elem[i].flags  |= (PBT_ELEMENT_SHRUNK_ZERO | PBT_ELEMENT_NEG_CHECK_DONE);
                            // see the matching int-path comment above: settle on the last
                            // (closest-to-zero) candidate tried, already clamped to the
                            // declared min for a positive-only range - not elem[i].lower,
                            // which never narrows away from the original declared min on its own
                            elem[i].last_fail.f = elem[i].upper.f = try_list.candidate[MAX_CANDIDATE -1].f;
                            if (elem[i].type == PBT_Elem_f32)
                            {
                                f32* ptr = (f32*)collection->ptr[i];
                                __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(elem[i].last_fail.f));
                                *ptr = _mm_cvtss_f32(vf);
                            }
                            else
                                memcpy(collection->ptr[i], &elem[i].last_fail.f, elem[i].size);

                            new_min_found = true;
                            break;
                        }
                        elem[i].flags |= PBT_ELEMENT_NEG_CHECK_DONE;
                    }

                    if (elem[i].flags & PBT_ELEMENT_SHRUNK_ZERO)
                    {
                        if (state == Together_Shrinker)
                            group_try_list[i].candidate_count = 0;
                        break;
                    }

                    if (state == Together_Shrinker)
                    {
                        group_try_list[i] = pbti_flts_canidate_gen(&elem[i]);
                        if (group_try_list[i].candidate_count > 0)
                            together_shrink_candidate = true;
                        break;
                    }

                    PBT_Candidate_List try_list = pbti_flts_canidate_gen(&elem[i]);
                    u8 count = 0;

                    while (!new_min_found && count < try_list.candidate_count)
                    {
                        if (elem[i].type == PBT_Elem_f32)
                        {
                            __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(try_list.candidate[count].f));
                            *(f32*)collection->ptr[i] = _mm_cvtss_f32(vf);
                        }
                        else
                            memcpy(collection->ptr[i], &try_list.candidate[count].f, elem[i].size);

                        if (printing)
                            print(test, *pTest, test->fp);

                        if (isfinite(try_list.candidate[count].f))
                        {
                            if (!pbt_run_check(test))
                            {
                                // guard against precision loss (e.g. upper-1 near DBL_MAX rounding
                                // right back to upper) reporting a "still fails" candidate that's
                                // bit-identical to the current upper - that's not real progress and
                                // would spin the outer shrink loop forever re-finding the same "new" min
                                if (try_list.candidate[count].f != elem[i].upper.f)
                                {
                                    elem[i].last_fail.f = elem[i].upper.f = try_list.candidate[count].f;

                                    new_min_found = true;

                                    ++shrinker_count;
                                }
                            }
                            else
                                elem[i].lower.f = try_list.candidate[count].f;

                        }
                        else
                            printf(PBT_YELLOW "WARNING: %0.12f was generated by candidate list\n" PBT_RESET, try_list.candidate[count].f);

                        ++count;
                    }

                    if (!new_min_found)
                    {
                        if (try_list.candidate_count <= 2 && try_list.candidate_count > 0)
                        {

                            u8 state = Decimal_Finding_Down;

                            f64 x = elem[i].last_fail.f;
                            const f64 x_before_refine = x;

                            f64 dec_prec = 0.1f;
                            while (dec_prec > (elem[i].type == PBT_Elem_f64 ? DBL_PERCISION : FLT_PERCISION))
                            {
                                // for cutting off when the property only has a certin precision
                                u8 cutoff = 10;

                                switch (state)
                                {
                                case Decimal_Finding_Up:
                                {
                                    u8 tries = 0;
                                    do
                                    {
                                        // dec_prec too small relative to x's magnitude to change it at all
                                        // (e.g. near DBL_MAX, x+0.1 rounds right back to x) - bail to a
                                        // smaller dec_prec instead of looping on a value that never moves
                                        if (isinf((x) + dec_prec) || (x) + dec_prec == (x))
                                            goto label_keep_state_collection;

                                        x += dec_prec;

                                        if (elem[i].type == PBT_Elem_f32)
                                        {
                                            f32* ptr = (f32*)collection->ptr[i];
                                            __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(x));
                                            *ptr = _mm_cvtss_f32(vf);
                                        }
                                        else
                                            memcpy(collection->ptr[i], &x, elem[i].size);

                                        if (printing)
                                            print(test, *pTest, test->fp);

                                        ++shrinker_count;

                                        // property may never flip back to failing in this direction at all
                                        // (e.g. a band/interval failing region, not a one-sided threshold) -
                                        // don't keep walking away from it forever, bail to a smaller dec_prec
                                        if (++tries >= cutoff)
                                            goto label_keep_state_collection;
                                    }
                                    while (pbt_run_check(test));

                                    state = Decimal_Finding_Down;
                                    break;
                                }

                                case Decimal_Finding_Down:
                                {
                                    u8 tries = 0;
                                    do
                                    {
                                        if (isinf((x) - dec_prec) || (x) - dec_prec == (x))
                                            goto label_keep_state_collection;

                                        x -= dec_prec;

                                        if (elem[i].type == PBT_Elem_f32)
                                        {
                                            f32* ptr = (f32*)collection->ptr[i];
                                            __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(x));
                                            *ptr = _mm_cvtss_f32(vf);
                                        }
                                        else
                                            memcpy(collection->ptr[i], &x, elem[i].size);

                                        if (printing)
                                            print(test, *pTest, test->fp);

                                        ++shrinker_count;

                                        if (++tries >= cutoff)
                                            goto label_keep_state_collection;
                                    }
                                    while (!pbt_run_check(test));

                                    state = Decimal_Finding_Up;
                                    break;
                                }

                                }
label_keep_state_collection:
                                dec_prec /= 10.0f;
                            }
                            if (state == Decimal_Finding_Up)
                                elem[i].last_fail.f = x += (dec_prec *10.0f);
                            else
                                elem[i].last_fail.f = x;

                            elem[i].lower.f = elem[i].upper.f = elem[i].last_fail.f;

                            // only report progress if refinement actually moved the value - every
                            // do-while attempt can bail as a no-op (precision loss, or an already-tight
                            // range), in which case x never changes and there is nothing new to shrink;
                            // claiming new_min_found here regardless would re-enter this whole block
                            // forever with no way to ever stop
                            if (x != x_before_refine)
                                new_min_found = true;
                        }

                        if (elem[i].type == PBT_Elem_f32)
                        {
                            f32* ptr = (f32*)collection->ptr[i];
                            __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(elem[i].last_fail.f));
                            *ptr = _mm_cvtss_f32(vf);
                        }
                        else
                            memcpy(collection->ptr[i], & elem[i].last_fail.f, elem[i].size);
                    }
                }
                break;


                case PBT_Elem_b8:
                {

                    if (state == Together_Shrinker)
                    {
                        if (elem[i].lower.u == elem[i].last_fail.u)
                        {
                            group_try_list[i].candidate_count = 0;
                            break;
                        }

                        group_try_list[i] = pbti_uint_canidate_gen(&elem[i]);
                        if (group_try_list[i].candidate_count > 0)
                            together_shrink_candidate = true;
                        break;
                    }

                    if (elem[i].lower.u == elem[i].last_fail.u)
                        break;

                    b8* b = (b8*)collection->ptr[i];

                    *b = !*b;

                    if (printing)
                        print(test, *pTest, test->fp);

                    if (!pbt_run_check(test))
                    {
                        *b = false; // lowest case if false (or both cases fail)
                        elem[i].last_fail.u = false;
                        new_min_found       = true;

                        ++shrinker_count;
                    }
                    else
                    {
                        *b = !*b;
                        elem[i].last_fail.u = *b;
                        elem[i].lower.u     = *b;
                    }
                }
                break;


                case PBT_Elem_String:
                {
                    strings = true;

                    if (state == Together_Shrinker)
                        break;

                    char* str          = *(char**)collection->ptr[i];
                    const u64 init_len = strlen(str);
                    if (elem[i].lower.u >= init_len)
                        break;

                    u64 failure_len          = init_len;
                    const u64 buffer_size    = failure_len +1;
                    const char* last_failure = (char*)PBT_REQUEST_MEMORY(buffer_size);
                    strncpy((char*)last_failure, str, failure_len);


                    u16 count      = 0;
                    u16 subset_div = 2;

                    while (1)
                    {
                        if (count == subset_div)
                        {
                            subset_div *= 2;
                            count       = 0;
                        }

                        if (subset_div > failure_len)
                            break;

                        // chunk is the part to dropped this iteraction
                        // finding the start and ending bytes
                        const u16 chunk_size  = failure_len / subset_div;
                        const u16 chunk_start = chunk_size * count;
                        const u16 chunk_end   = (count == subset_div - 1)
                                                ? failure_len
                                                : chunk_size * (count + 1);

                        const u16 part1_len = chunk_start;
                        const u16 part2_len = failure_len - chunk_end;
                        const u16 str_len   = part1_len + part2_len;

                        strncpy(str, last_failure, part1_len);
                        strncpy(str + part1_len, last_failure + chunk_end, part2_len);

                        ++count;
                        str[str_len] = '\0';

                        if (printing)
                            print(test, *pTest, test->fp);

                        if (!pbt_run_check(test))
                        {
                            ++shrinker_count;
                            snprintf((char*)last_failure, str_len +1, "%s", str);
                            failure_len = strlen(last_failure);
                            subset_div = 2;
                            count      = 0;
                        }
                    }
                    if (init_len > failure_len)
                        new_min_found = true;

                    strncpy(str, (char*)last_failure, failure_len);
                    PBT_FREE_MEMORY((void*)last_failure, buffer_size);

                }
                break;

                default:
                    printf("ERROR: PBT_Elem not known\n");
                    assert(0);
                }
            }

            if (state == Together_Neg_Test)
            {

                u8 together_count = 0;
                for (u64 i = 0; i < collection->elem_count; ++i)
                {
                    switch (elem[i].type)
                    {
                    case PBT_Elem_i32:
                    case PBT_Elem_i16:
                    case PBT_Elem_i8:
                    case PBT_Elem_i64:
                        if (!(elem[i].flags & PBT_ELEMENT_SHRUNK_ZERO))
                        {
                            elem[i].flags ^= elem[i].flags;
                            ++together_count;
                            group_try_list[i] = pbti_int_canidate_gen_neg_check(&elem[i]);
                            break;
                        }
                    case PBT_Elem_f64:
                    case PBT_Elem_f32:
                        if (!(elem[i].flags & PBT_ELEMENT_SHRUNK_ZERO))
                        {
                            elem[i].flags ^= elem[i].flags;
                            ++together_count;
                            group_try_list[i] = pbti_flt_canidate_gen_neg_check(&elem[i]);
                            break;
                        }
                    default:
                        group_try_list[i].candidate_count = 0;
                        break;
                    }
                }

                if (together_count)
                {
                    if (printing)
                        fprintf(test->fp, "starting Together_Neg_Test\n");

                    u8 try_count = 0;
                    while (try_count < MAX_CANDIDATE)
                    {
                        for (u64 i = 0; i < collection->elem_count; ++i)
                        {
                            void* try_ptr = group_try_list[i].candidate_count == 0
                                            ? (void*)&elem[i].last_fail.u
                                            : &group_try_list[i].candidate[try_count].u;
                            switch (elem[i].type)
                            {
                            case PBT_Elem_i32:
                            case PBT_Elem_i16:
                            case PBT_Elem_i8:
                            case PBT_Elem_i64:

                            case PBT_Elem_u64:
                            case PBT_Elem_u32:
                            case PBT_Elem_u16:
                            case PBT_Elem_u8:

                            case PBT_Elem_b8:
                            case PBT_Elem_Char:

                            case PBT_Elem_f64:
                                memcpy(collection->ptr[i], try_ptr, elem[i].size);
                                break;

                            case PBT_Elem_f32:
                            {

                                f32* ptr = (f32*)collection->ptr[i];
                                f64 val  = *(f64*)try_ptr;
                                __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(val));
                                *ptr = _mm_cvtss_f32(vf);
                            }
                            break;

                            case PBT_Elem_String:
                                break;

                            default:
                                printf("ERROR: PBT_Elem unknown\n");
                                assert(0);
                            }
                        }

                        if (printing)
                            print(test, *pTest, test->fp);

                        if (pbt_run_check(test))
                            break;
                        else
                            ++try_count;
                    }

                    if (try_count == MAX_CANDIDATE)
                    {
                        ++shrinker_count;

                        if (together_count == collection->elem_count)
                            goto fast_end_after_neg_together_label;

                        for (u64 i = 0; i < collection->elem_count; ++i)
                        {
                            switch (elem[i].type)
                            {
                            case PBT_Elem_i32:
                            case PBT_Elem_i16:
                            case PBT_Elem_i8:
                            case PBT_Elem_i64:
                                if (!(elem[i].flags & PBT_ELEMENT_SHRUNK_ZERO))
                                {
                                    // settle on the last (closest-to-zero) candidate tried,
                                    // already clamped to the declared min for a positive-only
                                    // range - not elem[i].lower, which stays at the original
                                    // declared min (e.g. INT64_MIN) when nothing ever narrows it
                                    elem[i].last_fail.i = elem[i].upper.i = group_try_list[i].candidate[MAX_CANDIDATE -1].i;
                                    elem[i].flags |= (PBT_ELEMENT_SHRUNK_ZERO | PBT_ELEMENT_NEG_CHECK_DONE);
                                }
                                break;

                            case PBT_Elem_f64:
                            case PBT_Elem_f32:
                                if (!(elem[i].flags & PBT_ELEMENT_SHRUNK_ZERO))
                                {
                                    elem[i].last_fail.f = elem[i].upper.f = group_try_list[i].candidate[MAX_CANDIDATE -1].f;
                                    elem[i].flags |= (PBT_ELEMENT_SHRUNK_ZERO | PBT_ELEMENT_NEG_CHECK_DONE);
                                }
                                break;
                            default:
                                break;
                            }
                        }
                        new_min_found = true;
                    }
                    if (printing)
                        fprintf(test->fp, "end Together_Neg_Test %s\n", new_min_found ? "with new min found" : "NO new min found");
                }

            }

            if (state == Together_Shrinker && together_shrink_candidate)
            {
                if (printing)
                    fprintf(test->fp, "starting Shrink together\n");

                u8 try_count          = 0;
                b8 no_more_candidates = false;
                while (!new_min_found && !no_more_candidates)
                {
                    no_more_candidates = true;
                    for (u64 i = 0; i < collection->elem_count; ++i)
                    {
                        if (elem[i].type == PBT_Elem_String)
                            continue;

                        void* try_ptr;
                        if (group_try_list[i].candidate_count == 0) // if no shrinking possibility, then the last failure
                            try_ptr = &elem[i].last_fail.u;
                        else if (group_try_list[i].candidate_count > try_count +1)
                        {
                            try_ptr = &group_try_list[i].candidate[try_count].u;
                            no_more_candidates = false; // there is more candidate rounds
                        }
                        else if (group_try_list[i].candidate_count > try_count)
                            try_ptr = &group_try_list[i].candidate[try_count].u;
                        else
                            try_ptr = &group_try_list[i].candidate[group_try_list->candidate_count -1].u; // stick to the end of the candidate list

                        switch (elem[i].type)
                        {
                        case PBT_Elem_i32:
                        case PBT_Elem_i16:
                        case PBT_Elem_i8:
                        case PBT_Elem_i64:

                        case PBT_Elem_u64:
                        case PBT_Elem_u32:
                        case PBT_Elem_u16:
                        case PBT_Elem_u8:

                        case PBT_Elem_b8:
                        case PBT_Elem_Char:

                        case PBT_Elem_f64:
                            memcpy(collection->ptr[i], try_ptr, elem[i].size);
                            break;

                        case PBT_Elem_f32:
                        {

                            f32* ptr = (f32*)collection->ptr[i];
                            f64 val  = *(f64*)try_ptr;
                            __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(val));
                            *ptr = _mm_cvtss_f32(vf);
                        }
                        break;

                        case PBT_Elem_String:
                            break;

                        default:
                            printf("ERROR: PBT_Elem unknown\n");
                            assert(0);
                        }
                    }

                    if (printing)
                        print(test, *pTest, test->fp);

                    ++try_count;

                    if (!pbt_run_check(test))
                    {
                        ++shrinker_count;
                        new_min_found = true;
                    }

                }
                if (printing)
                    fprintf(test->fp, "end Shrink together with %s\n", new_min_found ? "new minimum found" : "NO new minimum found");

            }


            if (new_min_found && state == Together_Shrinker)
            {

                for (u64 i = 0; i < collection->elem_count; ++i)
                {

                    switch (elem[i].type)
                    {
                    case PBT_Elem_i64:
                        elem[i].last_fail.i = elem[i].upper.i = (i64)*(i64*)collection->ptr[i];
                        break;
                    case PBT_Elem_i32:
                        elem[i].last_fail.i = elem[i].upper.i = (i64)*(i32*)collection->ptr[i];
                        break;
                    case PBT_Elem_i16:
                        elem[i].last_fail.i = elem[i].upper.i = (i64)*(i16*)collection->ptr[i];
                        break;
                    case PBT_Elem_i8:
                        elem[i].last_fail.i = elem[i].upper.i = (i64)*(i8*)collection->ptr[i];
                        break;

                    case PBT_Elem_u64:
                        elem[i].last_fail.u = elem[i].upper.u = *(u64*)collection->ptr[i];
                    case PBT_Elem_u32:
                        elem[i].last_fail.u = elem[i].upper.u = *(u32*)collection->ptr[i];
                        break;
                    case PBT_Elem_u16:
                        elem[i].last_fail.u = elem[i].upper.u = *(u16*)collection->ptr[i];
                        break;
                    case PBT_Elem_u8:
                        elem[i].last_fail.u = elem[i].upper.u = *(u8*)collection->ptr[i];
                        break;

                    case PBT_Elem_b8:
                        elem[i].last_fail.u = elem[i].upper.u = *(b8*)collection->ptr[i];
                        break;

                    case PBT_Elem_Char:
                        elem[i].last_fail.u = elem[i].upper.u = *(char*)collection->ptr[i];
                        break;

                    case PBT_Elem_f64:
                        elem[i].last_fail.f = elem[i].upper.f = (f64)*(f64*)collection->ptr[i];
                        break;
                    case PBT_Elem_f32:
                    {
                        f32* ptr = (f32*)collection->ptr[i];
                        __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(*ptr));
                        elem[i].last_fail.i = elem[i].upper.f = _mm_cvtss_f32(vf);
                    }
                    break;

                    case PBT_Elem_String:
                        break;


                    default:
                        printf("ERROR: PBT_Elem unknown\n");
                        assert(0);
                    }
                }
            }

            if (new_min_found)
                state = A_Then_B_Shriking;
        }
        ++state;
    }

fast_end_label:
    // restoring minimums on exit
    for (u64 i = 0; i < collection->elem_count; ++i)
    {
        switch (elem[i].type)
        {
        case PBT_Elem_i32:
        case PBT_Elem_i16:
        case PBT_Elem_i8:

        case PBT_Elem_u32:
        case PBT_Elem_u16:
        case PBT_Elem_u8:

        case PBT_Elem_b8:

        case PBT_Elem_Char:

        case PBT_Elem_i64:
        case PBT_Elem_f64:
        case PBT_Elem_u64:
            memcpy(collection->ptr[i], &elem[i].last_fail.u, elem[i].size);
            break;

        case PBT_Elem_f32:
        {
            f32* ptr = (f32*)collection->ptr[i];
            __m128 vf = _mm_cvtsd_ss(_mm_setzero_ps(), _mm_set_sd(elem[i].last_fail.f));
            *ptr = _mm_cvtss_f32(vf);
        }
        break;

        case PBT_Elem_String:
            break;

        default:
            printf("ERROR: PBT_Element unknown\n");
            assert(0);
        }
    }
fast_end_after_neg_together_label:

    if (printing)
        print(test, *pTest, test->fp);

    if (strings)
    {

        PBT_Collection* str_coll = pbt_collection_struct_init();
        for (u32 i = 0; i < collection->elem_count; ++i)
        {
            if (elem[i].type == PBT_Elem_String)
            {
                char* str     = *(char**)collection->ptr[i];
                const u32 len = strlen(str);
                for (u32 c = 0; c < len; ++c)
                    pbt_collection_add_elem(&str_coll, &str[c], PBT_Elem_Char, (PBT_Value)
                {
                    .u = 32
                });
            }
        }
        if (str_coll && str_coll->elem_count > 0)
        {
            test->test_flags |= PBT_LIB_SELF_CALL;

            shrinker_count += pbt_shrinker_collection(str_coll, test);
            test->test_flags &= ~(PBT_LIB_SELF_CALL);
        }
        pbt_collection_free(str_coll);
    }

    return shrinker_count;
}

static inline void** pbti_set_printing_test(const PBT_Test* test)
{
    switch (test->type)
    {
    case PBT_Testing_Property_Based:
        return &test->prop_test->testing.test;

    default:
        assert(0);
    }
}

/* Array Shrinker Implementation */
// TODO make binary-search style
void* pbt_shrinker_array(void** arr, u64* arr_len, const u64 size, u64* out_len, PBT_Test* test, u64* shrinker_count_out)
{
    u64 shrink_count = 0;

    const u64 orriginal_len   = *arr_len;
    const void* orriginal_ptr = *arr;

    const u64 cpy_size = *arr_len *size;
    void* cpy = PBT_REQUEST_MEMORY(cpy_size);
    memcpy(cpy, orriginal_ptr, orriginal_len *size);

    const b8 printing = test->fp && test->print
                        ? true
                        : false;
    void** pTest;

    u8* base_ptr = (u8*)(*arr);

    if (printing)
    {
        pTest = pbti_set_printing_test(test);
        fprintf(test->fp, "array shrink initial failure ");
        test->print(test, *pTest, test->fp);
    }

    // chop head
    do
    {
        memcpy((void*)orriginal_ptr, cpy, orriginal_len *size);

        base_ptr += size;
        *arr = base_ptr;
        --(*arr_len);

        ++shrink_count;
        if (printing)
            test->print(test, *pTest, test->fp);
    }
    while (!pbt_run_check(test) && *arr_len > 1);
    ++(*arr_len);
    base_ptr -= size;
    *arr = base_ptr;

    --shrink_count;
    // chop tail
    if (*arr_len > 1)
    {
        do
        {
            memcpy((void*)orriginal_ptr, cpy, orriginal_len *size);

            --(*arr_len);
            ++shrink_count;

            if (printing)
                test->print(test, *pTest, test->fp);

        }
        while (!pbt_run_check(test) && *arr_len > 1);
        ++(*arr_len);

        // cut middle
        if (*arr_len > 2)
        {
            const u64 mid_cpy_size = *arr_len * size;
            u8* mid_cpy = (u8*)PBT_REQUEST_MEMORY(mid_cpy_size);
            memcpy(mid_cpy, base_ptr, *arr_len * size);

            u64 index = 1;
            while (index < *arr_len - 1)
            {
                memcpy(base_ptr, mid_cpy, *arr_len * size);
                memcpy(base_ptr + index * size, mid_cpy + (index + 1) * size, size * (*arr_len - index - 1));

                --(*arr_len);
                *arr = base_ptr;

                if (printing)
                    test->print(test, *pTest, test->fp);

                if (pbt_run_check(test)) // passed -> revert
                {
                    ++(*arr_len);
                    memcpy(base_ptr, mid_cpy, *arr_len * size);
                    ++index;
                }
                else                        // still fails -> removal and restore
                {
                    ++shrink_count;
                    PBT_FREE_MEMORY(mid_cpy, mid_cpy_size);
                    mid_cpy = (u8*)PBT_REQUEST_MEMORY(*arr_len * size);
                    memcpy(mid_cpy, base_ptr, *arr_len * size);
                }
            }
            PBT_FREE_MEMORY(mid_cpy, mid_cpy_size);
        }
    }
    PBT_FREE_MEMORY(cpy, cpy_size);

    if (printing)
        test->print(test, *pTest, test->fp);

    // assigned out
    void* ret = *arr;
    const u64 val_out_len = *arr_len;

    // re-assigning
    *arr     = (void*)orriginal_ptr;
    *arr_len = orriginal_len;

    *out_len  = val_out_len;

    if (shrinker_count_out)
        *shrinker_count_out += shrink_count;

    return ret;
}

/* BST Shrinker Implementation */
typedef struct PBT_BST_Context
{
    void** root;
    u64* node_count;
    u64 left_offset;
    u64 right_offset;
    u64 key_offset;
    u64 size;
    u64 count;
    PBT_BST_Cmp cmp;
} PBT_BST_Context;

b8 pbt_bst_set_context(PBT_BST_Context* context, void** root, void* left_ptr, void* right_ptr, void* key_ptr, const u64 size, u64 count, PBT_BST_Cmp cmp_func, u64* node_count)
{
    if (!context || (!root || !left_ptr || !right_ptr || !key_ptr && count != 0) || !cmp_func)
    {
        printf("ERROR: pbt bst context missing inputs\n");
        return false;
    }
    uintptr_t struct_ptr = (uintptr_t)*root;
    uintptr_t left       = (uintptr_t)left_ptr;
    uintptr_t right      = (uintptr_t)right_ptr;
    uintptr_t key        = (uintptr_t)key_ptr;

    context->right_offset = right -struct_ptr;
    context->left_offset  = left -struct_ptr;
    context->key_offset   = key -struct_ptr;
    if (context->right_offset >= size || context->left_offset >= size || context->key_offset >= size)
    {
        printf("ERROR: size inconsistent with ptrs. all pointers given must be from the same node\n");
        return false;
    }

    if (context->left_offset == context->right_offset || context->left_offset == context->key_offset || context->right_offset == context->key_offset)
    {
        printf("ERROR: left/right/key offsets collide - likely passed the same field pointer twice\n");
        return false;
    }

    context->root  = root;
    context->size  = size;
    context->cmp   = cmp_func;
    context->count = count;

    context->node_count = node_count;

    return true;
}

typedef struct PBT_BST_Node PBT_BST_Node;
typedef struct PBT_BST_Node
{
    PBT_BST_Node* left;
    PBT_BST_Node* right;
    u8 data[];
} PBT_BST_Node;

typedef struct
{
    PBT_BST_Node* root;

    u64 node_count;
    u64 node_max;
    u64 node_size;
} PBT_BST;

#include <sys/prctl.h>
#define PBT_PAGE_ID "pbt_page_mem"
PBT_BST* pbti_bst_init(const u32 node_size, const u32 node_count)
{
    PBT_BST* bst = (PBT_BST*)PBT_REQUEST_MEMORY(sizeof(PBT_BST) + ((sizeof(PBT_BST_Node) +node_size) *node_count));
    prctl(PR_SET_VMA, PR_SET_VMA_ANON_NAME, bst, sizeof(PBT_BST) + ((sizeof(PBT_BST_Node) +node_size) *node_count), PBT_PAGE_ID);

    bst->node_max  = node_count;
    bst->node_size = sizeof(PBT_BST_Node) +node_size;

    return bst;
}

PBT_BST_Node* pbti_bst_insert(PBT_BST* tree, void* insert_node, PBT_BST_Node* node, PBT_BST_Context* info)
{
    if (node == NULL)
    {
        assert(tree->node_count < tree->node_max);
        u8* ptr = (u8*)(tree + 1) +(tree->node_size *tree->node_count++);
        PBT_BST_Node* n = (PBT_BST_Node*)ptr;

        assert(n);
        memcpy(n->data, insert_node, info->size);
        n->left  = NULL;
        n->right = NULL;

        return n;
    }
    const i32 cmp = info->cmp((u8*)insert_node +info->key_offset, (u8*)node->data +info->key_offset);

    if (cmp == 0)
    {
        assert(0);
        memcpy(node->data, insert_node, info->size);
        return node;
    }

    if (cmp < 0)
        node->left = pbti_bst_insert(tree, insert_node, node->left, info);
    else
        node->right = pbti_bst_insert(tree, insert_node, node->right, info);

    return node;
}

static void pbti_bst_cpy_node(void* node, PBT_BST* cpy, PBT_BST_Context* info)
{
    if (node == NULL)
        return;

    cpy->root = pbti_bst_insert(cpy, node, cpy->root, info);

    void* left  = *(void**)((u8*)node +info->left_offset);
    void* right = *(void**)((u8*)node +info->right_offset);

    pbti_bst_cpy_node(left, cpy, info);
    pbti_bst_cpy_node(right, cpy, info);
}

PBT_BST* pbt_bst_cpy(PBT_BST_Context* info)
{
    PBT_BST* bst = pbti_bst_init(info->size, info->count);

    pbti_bst_cpy_node(*info->root, bst, info);

    return bst;
}

void pbti_bst_tree_free(PBT_BST* tree)
{
    PBT_FREE_MEMORY(tree, sizeof(PBT_BST) + tree->node_size *tree->node_max);
}

void* pbti_bst_node_revert(PBT_BST_Node* node, PBT_BST_Context* info, void* buffer, u64* idx)
{
    if (node == NULL)
        return NULL;


    void* slot = (u8*)buffer + (info->size * (*idx)++);

    memcpy(slot, node->data, info->size);

    void** left = (void**)((u8*)slot +info->left_offset);
    *left = pbti_bst_node_revert(node->left, info, buffer, idx);

    void** right = (void**)((u8*)slot +info->right_offset);
    *right = pbti_bst_node_revert(node->right, info, buffer, idx);

    return slot;
}

void pbt_bst_revert(PBT_BST_Context* info, PBT_BST* cpy)
{
    void* buffer = PBT_REQUEST_MEMORY(info->size *info->count);
    prctl(PR_SET_VMA, PR_SET_VMA_ANON_NAME, buffer, info->size *info->count, PBT_PAGE_ID);
    u64 idx = 0;

    *info->root = pbti_bst_node_revert(cpy->root, info, buffer, &idx);

    if (info->node_count)
        *info->node_count = info->count;
}

void pbt_bst_free_memory()
{
    FILE* fp = fopen("/proc/self/maps", "r");
    char line[256];
    char str[16];

    uintptr_t base;
    uintptr_t end;

    char test[32];
    snprintf(test, sizeof(test), "[anon:%s]", PBT_PAGE_ID);
    const size_t test_len = strlen(test);

    while (fgets(line, sizeof(line), fp) != NULL)
    {
        i32 i = sscanf(line, "%lx-%lx %*s %*x %*u:%*u %*u %15[^\n]", &base, &end, str);

        if (i == 3)
        {
            if (strncmp(str, test, test_len) == 0)
                munmap((void*)base, end-base);
        }
    }

    fclose(fp);

}

void pbti_bst_count_level_decision(void* root, PBT_BST_Context* ctx, u32* out_count, u32 level, u32 current_level)
{
    if (!root || level < current_level)
        return;

    void* left  = *(void**)((u8*)root +ctx->left_offset);
    void* right = *(void**)((u8*)root +ctx->right_offset);
    if (level == current_level)
    {
        if (left != NULL)
            ++*out_count;

        if (right != NULL)
            ++*out_count;

        return;
    }

    pbti_bst_count_level_decision(left, ctx, out_count, level, current_level +1);
    pbti_bst_count_level_decision(right, ctx, out_count, level, current_level +1);
}

void pbti_bst_next_level_decision(void*** out_ptr, void* root, PBT_BST_Context* ctx, u32* count, u32 search, u32 level, u32 current_level)
{
    if (!root || level < current_level || *count > search)
        return;

    void* left  = *(void**)((u8*)root +ctx->left_offset);
    void* right = *(void**)((u8*)root +ctx->right_offset);
    if (level == current_level)
    {
        if (left != NULL)
        {
            if (*count == search)
                *out_ptr = (void**)((u8*)root +ctx->left_offset);
            ++*count;
        }

        if (right != NULL)
        {
            if (*count == search)
                *out_ptr = (void**)((u8*)root +ctx->right_offset);
            ++*count;
        }
        return;
    }

    pbti_bst_next_level_decision(out_ptr, left, ctx, count, search, level, current_level +1);
    pbti_bst_next_level_decision(out_ptr, right, ctx, count, search, level, current_level +1);
}

void pbti_bst_count_sub_tree(void* root, PBT_BST_Context* ctx, u64* out_count)
{
    if (!root)
        return;

    ++*out_count;

    pbti_bst_count_sub_tree(*(void**)((u8*)root +ctx->left_offset), ctx, out_count);
    pbti_bst_count_sub_tree(*(void**)((u8*)root +ctx->right_offset), ctx, out_count);
}

u64 pbt_shrinker_bst(PBT_BST_Context* ctx, PBT_Test* test)
{
    u64 shrink_count = 0;
    b8 printing = test->print && test->fp ? true : false;
    void** pTest;

    PBT_BST* initial_cpy = pbt_bst_cpy(ctx);
    pbt_bst_revert(ctx, initial_cpy);
    pbti_bst_tree_free(initial_cpy);

    if (printing)
    {
        pTest = pbti_set_printing_test(test);
        fprintf(test->fp, "Initial failure input:\n");
        test->print(test, *pTest, test->fp);
        fprintf(test->fp, "\targ after check:\n");

        PBT_BST* cpy = pbt_bst_cpy(ctx);

        pbt_run_check(test);
        test->print(test, *pTest, test->fp);

        void* old_root = *ctx->root;
        pbt_bst_revert(ctx, cpy);
        PBT_FREE_MEMORY(old_root, ctx->size *ctx->count);
        pbti_bst_tree_free(cpy);

        fprintf(test->fp, "-----\nShrink trace:\n");
    }


    b8 new_min_found = true;
    while (new_min_found)
    {
        new_min_found = false;

        u32 level  = 0;
        void* root = *ctx->root;

        *ctx->root = NULL;

        if (printing)
            test->print(test, *pTest, test->fp);

        if (!pbt_run_check(test))
        {
            ++shrink_count;
            return shrink_count;
        }

        *ctx->root = root;

        while (!new_min_found)
        {
            u32 tries = 0;
            pbti_bst_count_level_decision(*ctx->root, ctx, &tries, level, 0);
            if (tries == 0)
                break;

            for (u32 i = 0; i < tries && !new_min_found; ++i)
            {
                PBT_BST* cpy = pbt_bst_cpy(ctx);
                u32 idx = 0;
                void** connection;
                pbti_bst_next_level_decision(&connection, *ctx->root, ctx, &idx, i, level, 0);

                *connection   = NULL;
                u64 new_count = 0;
                pbti_bst_count_sub_tree(*ctx->root, ctx, &new_count);
                if (ctx->node_count)
                    *ctx->node_count = new_count;


                if (printing && new_count < cpy->node_count)
                    test->print(test, *pTest, test->fp);

                if (new_count < cpy->node_count && !pbt_run_check(test))
                {
                    ++shrink_count;
                    new_min_found = true;
                    ctx->count = new_count;
                }
                else
                {
                    void* old_root = *ctx->root;
                    pbt_bst_revert(ctx, cpy);
                    PBT_FREE_MEMORY(old_root, ctx->size *ctx->count);
                }

                pbti_bst_tree_free(cpy);
            }
            ++level;
        }
    }

    if (ctx->count > 1)
    {
        new_min_found = true;
        while (new_min_found && ctx->count > 1)
        {
            PBT_BST* cpy = pbt_bst_cpy(ctx);
            void* root = *ctx->root;
            void* left  = *(void**)((u8*)root +ctx->left_offset);
            void* right = *(void**)((u8*)root +ctx->right_offset);

            *ctx->root = left
                         ? left
                         : right;

            if (ctx->node_count)
                --*ctx->node_count;

            if (printing)
                test->print(test, *pTest, test->fp);

            if (!pbt_run_check(test))
            {
                ++shrink_count;
                new_min_found = true;
                --ctx->count;
            }
            else
            {
                void* old_root = *ctx->root;
                pbt_bst_revert(ctx, cpy);
                PBT_FREE_MEMORY(old_root, ctx->size *ctx->count);
                new_min_found = false;
            }

            pbti_bst_tree_free(cpy);
        }
    }

    if (ctx->count > 1)
    {
        new_min_found = true;
        while (new_min_found && ctx->count > 1)
        {
            PBT_BST* cpy = pbt_bst_cpy(ctx);
            void* root = *ctx->root;

            void** before  = ctx->root;
            void*  current = root;

            void* left  = *(void**)((u8*)current +ctx->left_offset);
            void* right = *(void**)((u8*)current +ctx->right_offset);

            while (left || right)
            {
                if (right)
                {
                    before  = (void**)((u8*)current +ctx->right_offset);
                    current = right;
                }
                else
                {
                    before  = (void**)((u8*)current +ctx->left_offset);
                    current = left;
                }

                left  = *(void**)((u8*)current +ctx->left_offset);
                right = *(void**)((u8*)current +ctx->right_offset);
            }

            *before = NULL;

            if (ctx->node_count)
                --*ctx->node_count;

            if (printing)
                test->print(test, *pTest, test->fp);

            if (!pbt_run_check(test))
            {
                ++shrink_count;
                new_min_found = true;
                --ctx->count;
            }
            else
            {
                void* old_root = *ctx->root;
                pbt_bst_revert(ctx, cpy);
                PBT_FREE_MEMORY(old_root, ctx->size *ctx->count);
                new_min_found = false;
            }

            pbti_bst_tree_free(cpy);
        }

    }


    if (printing)
    {
        fprintf(test->fp, "shortest failure case:\n");
        test->print(test, *pTest, test->fp);
    }

    return shrink_count;
}

static PBT_Collection* pbti_init_rng_collection(PBT_Test* test, PBT_Tag_Value* values, const u64 count)
{
    if (test->tag_count == 0)
        return NULL;

    PBT_Collection* collection = pbt_collection_struct_init();
    for (u32 i = 0; i < count; ++i)
    {
        u32 index  = 0;

        pbti_build_collection_r(&collection, test->gen_Tag[i].gen_info, &index, (u8*)values[i].misc, 0);
    }

    return collection;
}

typedef struct
{
    u32 hit_count;
    b8 label_eg_printed;
} PBT_Label_Info;

#define PBT_MAX_LABELS 20
typedef struct PBT_Label_Ctrl
{
    PBT_Print print;
    u8 label_count;
    u8 last_hit;  // for failure case
    char* label_str[PBT_MAX_LABELS];
    PBT_Label_Info label[PBT_MAX_LABELS];
} PBT_Label_Ctrl;

static void pbti_label_check(PBT_Test* test, PBT_Label_Ctrl* ctrl, PBT_Label func, void* args, const PBT_Tag_Value* values, b8* print_warned)
{
    if (!func)
        return;

    const char* label = func(test, args);

    for (u8 i = 0; i < ctrl->label_count; ++i)
    {
        if (ctrl->label_str[i] == label)
        {
            ++ctrl->label[i].hit_count;
            ctrl->last_hit = i;
            return;
        }
    }

    if (ctrl->label_count >= PBT_MAX_LABELS)
    {
        printf(PBT_RED "ERROR: max labels hit. max: %u\n" PBT_RESET, PBT_MAX_LABELS);
        return;
    }

    ctrl->label_str[ctrl->label_count] = (char*)label;
    PBT_Label_Info* l = &ctrl->label[ctrl->label_count++];

    if (test->test_flags & PBT_LABEL_EXAMPLE && !l->label_eg_printed)
    {
        if (!ctrl->print && ctrl->label_count == 1)
        {
            printf(PBT_MAGENTA"[PBT_Info] no printing function given, defaulting to pbt's gen pretty print\n\n" PBT_RESET);
            *print_warned = true;
        }

        if (!ctrl->print)
        {
            printf("\tlabel: " PBT_BGREEN"%s\n" PBT_RESET, label);
            for (u32 i = 0; i < test->tag_count; ++i)
                pbti_generator_pretty_print_single_gen(test->gen_Tag[i].gen_info, (u8*)values[i].misc);
            printf("\n");
        }
        else
        {
            printf("\tlabel: " PBT_BGREEN"%s\n" PBT_RESET, label);
            ctrl->print(test, args, NULL);
        }
    }
    ctrl->last_hit = ctrl->label_count -1;
    l->hit_count = 1;
}

/* Property-Based Test */
void pbt_property_run(PBT_Test* test, Property_Test property, PBT_Label label_func, Prop_Shrinker shrinker, PBT_Print print, const u64 test_count, const u64 flags, const char* info)
{
    if (property == NULL)
    {
        printf(PBT_RED "[PBT_ERROR] property NULL\n");
        return;
    }

    const u32 tag_count = test->tag_count;

    PBT_Generator* generator[tag_count];
    PBT_Tag_Value tag_value[tag_count];

    test->tag_value = tag_value;

    // generator tests
    for (u32 i = 0; i < tag_count; ++i)
    {
        generator[i]     = pbti_generator(test, test->gen_Tag[i].gen_info, test_count);
        tag_value[i].tag = test->gen_Tag[i].tag;
    }

    PBT_Label_Ctrl label      = {0};
    test->prop_test->property = property;
    test->print = label.print = print;

    if (test->fp)
        fprintf(test->fp, "==========================================================\nProperty-Based Test: %s\n\n", info);
    printf("==========================================================\ntest: %s\n\n", info);

    PBT_Property_Test* prop_test = &test->prop_test->testing;
    Prop_Generator gen                = test->prop_test->generator;

    u64 check       = 0;
    b8 check_passed = true;

    b8 print_warned = false;

    for ( ; check < test_count && check_passed; ++check)
    {
        // assigning value tag's
        for (u32 i = 0; i < tag_count; ++i)
            tag_value[i].misc = generator[i]->gen_Buffer + (generator[i]->elem_size *check);

        if (gen)
        {
            gen(test, prop_test);
            if (!prop_test->test && prop_test->structure)
                prop_test->test = prop_test->structure;
        }
        else
        {
            if (tag_count)
                prop_test->test = tag_value[0].misc;
        }

        pbti_label_check(test, &label, label_func, prop_test->test, tag_value, &print_warned);


        property(test, prop_test->test, &check_passed);


        if (check_passed && test->test_flags & PBT_PRINT_ALL && print && test->fp)
        {
            fprintf(test->fp, "test %lu passed:\n", check);
            print(test, prop_test->test, test->fp);
        }

        if (test->prop_test->between)
            test->prop_test->between(prop_test);
    }


    if (!check_passed)
        printf("\tfailure found after %lu checks\n", check);
    else
    {
        printf("\tall checks (%lu) passed\n\tproperties:\n", check);
        for (u8 i = 0; i < PBT_MAX_PROP; ++i)
        {
            if (test->prop_Tested[i] == NULL)
                break;
            printf("\t- %s\n", test->prop_Tested[i]);
        }
    }

    if (label_func && check_passed)
    {
        printf("\n\tLabels:\n");
        for (u8 k = 0; k < label.label_count; ++k)
        {
            printf("\t%s hit: %u (%0.2f%%)\n", label.label_str[k], label.label[k].hit_count, ((f32)label.label[k].hit_count / check)*100);
            printf("\n");
        }
    }


    if (!check_passed)
    {
        // pbt's gen shrinker
        PBT_Collection* collection = flags & PBT_NO_LIB_SHRINKING
                                     ? NULL
                                     : pbti_init_rng_collection(test, tag_value, test->tag_count);

        u64 shrinker_count = 0;
        if (collection)
        {
            test->test_flags |= PBT_LIB_SELF_CALL;

            shrinker_count += pbt_shrinker_collection(collection, test);
            pbt_collection_free(collection);

            test->test_flags &= ~(PBT_LIB_SELF_CALL);
        }

        if (flags & PBT_NO_GEN_BETWEEN_SHRINKING)
            test->test_flags |= PBT_USER_NO_GEN;

        if (shrinker)
            shrinker_count += shrinker(test, prop_test);
        else
        {
            if (gen)
            {
                gen(test, prop_test);
                if (!prop_test->test && prop_test->structure)
                    prop_test->test = prop_test->structure;
            }
            else
                prop_test->test = tag_value[0].misc;
        }

        test->test_flags &= ~(PBT_NO_GEN_BETWEEN_SHRINKING);

        memset(test->counter_example, 0, PBT_STR_SIZE);

        check_passed = true;
        property(test, prop_test->test, &check_passed);
        if (check_passed)
            printf("[PBT_ERROR]: after shrinker arg no longer fails\n");

        if (!check_passed)
        {
            if (label_func)
                printf("\t\tin label: %s\n\n", label.label_str[label.last_hit]);

            if (test->prop_name)
                printf("failed at property: " PBT_BKG_RED " %s " PBT_RESET, test->prop_name);

            printf("\n\n\tminimum failed case after %lu shrinks\n", shrinker_count);
            if (print)
                print(test,prop_test->test, NULL);
            else
            {
                for (u32 i = 0; i < tag_count; ++i)
                {
                    printf("tag: \"%s\"\n", test->gen_Tag[i].tag);
                    pbti_generator_pretty_print_single_gen(test->gen_Tag[i].gen_info, (u8*)tag_value[i].misc);
                }
            }


            if (strlen(test->counter_example) > 0)
                printf("\ncounter: %s\n", test->counter_example);
        }

    }

    if (test->prop_test->after)
        test->prop_test->after(prop_test);

    if (test->fp)
        fprintf(test->fp, "==========================================================\n\n");
    printf("==========================================================\n\n");

    for (u32 i = 0; i < tag_count; ++i)
        pbti_destroy_gen(generator[i]);

    pbti_test_free(test);
}

void pbt_model_run(PBT_Test* test, Model_Test model_test, PBT_Label label_func, Model_Shrinker shrinker, PBT_Print print, const u64 test_count, const u64 flags, const char* info)
{
    if (model_test == NULL || test->model_test->generator == NULL || test->model_test->cmp == NULL)
    {
        printf(PBT_RED "[PBT_ERROR] %s NULL\n", !model_test ? "Model_Test" : !test->model_test->cmp ? "Model_CMP" : "Model_Generator");
        return;
    }

    const u32 tag_count = test->tag_count;

    PBT_Generator* generator[tag_count];
    PBT_Tag_Value tag_value[tag_count];

    test->tag_value = tag_value;

    // generator tests
    for (u32 i = 0; i < tag_count; ++i)
    {
        generator[i]     = pbti_generator(test, test->gen_Tag[i].gen_info, test_count);
        tag_value[i].tag = test->gen_Tag[i].tag;
    }

    PBT_Label_Ctrl label       = {0};
    test->model_test->property = model_test;
    test->print = label.print  = print;

    if (test->fp)
        fprintf(test->fp, "==========================================================\nModel-Based Test: %s\n\n", info);
    printf("==========================================================\ntest: %s\n\n", info);

    PBT_Model_Test* m_test = &test->model_test->testing;
    Model_Generator gen     = test->model_test->generator;
    Model_CMP cmp           = test->model_test->cmp;
    Model_Between between   = test->model_test->between;

    u64 check       = 0;
    b8 check_passed = true;

    b8 print_warned = false;

    for ( ; check < test_count && check_passed; ++check)
    {
        // assigning value tag's
        for (u32 i = 0; i < tag_count; ++i)
            tag_value[i].misc = generator[i]->gen_Buffer + (generator[i]->elem_size *check);

        gen(test, m_test);

        pbti_label_check(test, &label, label_func, m_test, tag_value, &print_warned);


        model_test(test, m_test, &check_passed);

        if (check_passed && test->test_flags & PBT_PRINT_ALL && print && test->fp)
        {
            fprintf(test->fp, "test %lu passed:\n", check);
            print(test, m_test, test->fp);
        }


        if (between)
            between(m_test);
    }


    if (!check_passed)
        printf("\tfailure found after %lu checks\n", check);
    else
    {
        printf("\tall checks (%lu) passed\n\tproperties:\n", check);
        for (u8 i = 0; i < PBT_MAX_PROP; ++i)
        {
            if (test->prop_Tested[i] == NULL)
                break;
            printf("\t- %s\n", test->prop_Tested[i]);
        }
    }

    if (label_func && check_passed)
    {
        printf("\n\tLabels:\n");
        for (u8 k = 0; k < label.label_count; ++k)
        {
            printf("\t%s hit: %u (%0.2f%%)\n", label.label_str[k], label.label[k].hit_count, ((f64)label.label[k].hit_count / check)*100);
            printf("\n");
        }
    }


    if (!check_passed)
    {
        // pbt's gen shrinker
        PBT_Collection* collection = flags & PBT_NO_LIB_SHRINKING
                                     ? NULL
                                     : pbti_init_rng_collection(test, tag_value, test->tag_count);

        u64 shrinker_count = 0;
        if (collection)
        {
            test->test_flags |= PBT_LIB_SELF_CALL;

            shrinker_count += pbt_shrinker_collection(collection, test);
            pbt_collection_free(collection);

            test->test_flags &= ~(PBT_LIB_SELF_CALL);
        }

        if (flags & PBT_NO_GEN_BETWEEN_SHRINKING)
            test->test_flags |= PBT_USER_NO_GEN;

        if (shrinker)
            shrinker_count += shrinker(test, m_test);
        else
            gen(test, m_test);

        test->test_flags &= ~(PBT_NO_GEN_BETWEEN_SHRINKING);

        memset(test->counter_example, 0, PBT_STR_SIZE);

        check_passed = true;
        model_test(test, m_test, &check_passed);


        if (check_passed)
            printf("[PBT_ERROR]: after shrinker arg no longer fails\n");
        else
        {
            if (label_func)
                printf("\t\tin label: %s\n\n", label.label_str[label.last_hit]);

            if (test->prop_name)
                printf("failed at property: " PBT_BKG_RED " %s " PBT_RESET, test->prop_name);

            printf("\n\n\tminimum failed case after %lu shrinks\n", shrinker_count);
            if (print)
                print(test, m_test, test->fp);
            else
            {
                for (u32 i = 0; i < tag_count; ++i)
                {
                    printf("tag: \"%s\"\n", test->gen_Tag[i].tag);
                    pbti_generator_pretty_print_single_gen(test->gen_Tag[i].gen_info, (u8*)tag_value[i].misc);
                }
            }

            if (strlen(test->counter_example) > 0)
                printf("\ncounter: %s\n", test->counter_example);
        }

    }

    if (test->model_test->after)
        test->model_test->after(m_test);

    if (test->fp)
        fprintf(test->fp, "==========================================================\n\n");
    printf("==========================================================\n\n");

    for (u32 i = 0; i < tag_count; ++i)
        pbti_destroy_gen(generator[i]);

    pbti_test_free(test);
}

/* State-Machine Testing */

void pbt_add_state_setup(PBT_Test* test, State_SetUp setup, State_Transition_Rng rng, const char* setup_name)
{
    if (setup == NULL)
        return;

    test->state_machine->setup      = setup;
    test->state_machine->setup_name = setup_name;

    assert(test->tag_count == 0);
    rng(test);
    test->state_machine->setup_rng_count = test->tag_count;
}

void pbt_add_state_transition(PBT_Test* test, State_Transition_Holder transition, const char* name, State_Transition_Rng rng)
{
    PBT_State_Machine* s = test->state_machine;

    if (s->transition_count >= PBT_MAX_API_CALLS)
    {
        printf(PBT_RED "[PBT_ERROR] max api calls hit (%d), change macro for more slots\n" PBT_RESET, PBT_MAX_API_CALLS);
        return;
    }

    PBT_State_Function* f  = &s->transition[s->transition_count++];

    f->name       = name;
    f->transition = transition.func;
    f->percentage = transition.percentage;

    // setting any rng that is needed in the transition functions
    f->rng_start_index = test->tag_count;
    rng(test);
    f->rng_count       = test->tag_count - f->rng_start_index;
}

#define PBT_STATE_GEN_MAX 20
typedef struct State_Transition_Gen
{
    u32 state[PBT_STATE_GEN_MAX];
    u8 state_weighting[PBT_STATE_GEN_MAX];
    u8 count;
} State_Transition_Gen;

void pbt_add_transition_gen(PBT_Test* test, State_Transition_Gen* state_gen, State_Transition_Holder state)
{
    if (state_gen->count == PBT_STATE_GEN_MAX)
    {
        printf(PBT_YELLOW "[PBT_WARNING] only a max of %d potential state transition decision from STATE_GEN\n" PBT_RESET, PBT_STATE_GEN_MAX);
        return;
    }
    else if (test->type != PBT_Testing_State_Machine)
    {
        printf(PBT_RED "[PBT_ERROR] Testing type not state-machine testing\n" PBT_RESET);
        assert(0);
        return;
    }

    PBT_State_Machine* sm = test->state_machine;
    for (u32 i = 0; i < sm->transition_count; ++i)
    {
        if (sm->transition[i].transition == state.func)
        {
            state_gen->state[state_gen->count]             = i;
            state_gen->state_weighting[state_gen->count++] = state.percentage;
            return;
        }
    }

    printf(PBT_YELLOW "[PBT_WARNING] state-transition %p is not loaded into state-machine\n" PBT_RESET, state.func);
}


void* pbt_new_sym_ref(PBT_Test* test, const u64 handle, const u64 size)
{
    if (test->type != PBT_Testing_State_Machine)
    {
        printf(PBT_YELLOW "[PBT_WARNING] testing type not state-machine testing\n PBT_RESET");
        return NULL;
    }

    PBT_State_Machine* sm = test->state_machine;
    if (sm->sym_ref_hashMap == NULL) // init new on first assignment
        sm->sym_ref_hashMap = pbt_hashMap_init(size, HASHMAP_DEFULT_INIT);

    if (sm->sym_ref_hashMap->slot_size < size)
    {
        printf(PBT_RED "[PBT_ERROR] sym_ref slot request is larger than hashMap slot_size\n\tNote: if variable len is needed, send in always the biggest slot size needed for the test\n" PBT_RESET);
        assert(0);
        return NULL;
    }

    void* ret = pbt_hashMap_insert(handle, sm->sym_ref_hashMap);
    memset(ret, 0, size);

    return ret;
}

void* pbt_get_sym_ref(PBT_Test* test, const u64 handle)
{
    if (test->type != PBT_Testing_State_Machine)
    {
        printf(PBT_YELLOW "[PBT_WARNING] testing type not state-machine testing\n PBT_RESET");
        return NULL;
    }
    if (test->state_machine->sym_ref_hashMap == NULL)
    {
        printf(PBT_RED "[PBT_ERROR] Symbolic Reference Hashmap NULL\n PBT_RESET");
        assert(0);
        return NULL;
    }


    PBT_State_Machine* sm = test->state_machine;

    return pbt_hashMap_lookup(handle, test->state_machine->sym_ref_hashMap);
}

void pbt_remove_sym_ref(PBT_Test* test, const u64 handle)
{
    if (test->type != PBT_Testing_State_Machine)
    {
        printf(PBT_YELLOW "[PBT_WARNING] testing type not state-machine testing\n PBT_RESET");
        return;
    }
    else if (test->state_machine->sym_ref_hashMap == NULL)
    {
        printf(PBT_RED "[PBT_ERROR] Symbolic Reference Hashmap NULL\n PBT_RESET");
        assert(0);
        return;
    }
    pbt_hashMap_delete(handle, test->state_machine->sym_ref_hashMap);
}

/***************************************************************
 Macro's for State-Transitions
 -> A Maximum of 10 arguments (plus the model/sut ptr)
    can be kept track of (if more are needed, expand the macro's
 -> Pointer to model/sut must be the first argument
 -> Model's abstract function's must take the same arguments
    and named abst__(model's function)

 **************************************************************/

#define __pbt_arg_value(type, slot) _Generic((type)0,   \
    u8:   *(u8*)(slot),                                 \
    u16:  *(u16*)(slot),                                \
    u32:  *(u32*)(slot),                                \
    u64:  *(u64*)(slot),                                \
    i8:   *(i8*)(slot),                                 \
    i16:  *(i16*)(slot),                                \
    i32:  *(i32*)(slot),                                \
    i64:  *(i64*)(slot),                                \
    f32:  *(f32*)(slot),                                \
    f64:  *(f64*)(slot),                                \
    char: *(char*)(slot),                               \
    default: (type)(slot))

/* pull one field out of a (type, name, gen) tuple */
#define __PBT_ARG_TYPE(type, name, gen) type
#define __PBT_ARG_NAME(type, name, gen) name
#define __PBT_ARG_GEN(type, name, gen)  gen

#define __PBT_ARGN(_0,_1,_2,_3,_4,_5,_6,_7,_8,_9,_10, N, ...) N
#define PBT_ARG_COUNT(...) __PBT_ARGN(0, ##__VA_ARGS__, 10,9,8,7,6,5,4,3,2,1,0)

#define __PBT_STRINGIZE_(x) #x
#define __PBT_STRINGIZE(x) __PBT_STRINGIZE_(x)


#define __PBT_CONCAT_(a, b) a##b
#define __PBT_CONCAT(a, b) __PBT_CONCAT_(a, b)

/* real parameter list: "type1 name1, type2 name2, ..." */
#define __PBT_PARAMS_1(a1)             __PBT_ARG_TYPE a1 __PBT_ARG_NAME a1
#define __PBT_PARAMS_2(a1,a2)          __PBT_PARAMS_1(a1), __PBT_ARG_TYPE a2 __PBT_ARG_NAME a2
#define __PBT_PARAMS_3(a1,a2,a3)       __PBT_PARAMS_2(a1,a2), __PBT_ARG_TYPE a3 __PBT_ARG_NAME a3
#define __PBT_PARAMS_4(a1,a2,a3,a4)    __PBT_PARAMS_3(a1,a2,a3), __PBT_ARG_TYPE a4 __PBT_ARG_NAME a4
#define __PBT_PARAMS_5(a1,a2,a3,a4,a5)             __PBT_PARAMS_4(a1,a2,a3,a4), __PBT_ARG_TYPE a5 __PBT_ARG_NAME a5
#define __PBT_PARAMS_6(a1,a2,a3,a4,a5,a6)          __PBT_PARAMS_5(a1,a2,a3,a4,a5), __PBT_ARG_TYPE a6 __PBT_ARG_NAME a6
#define __PBT_PARAMS_7(a1,a2,a3,a4,a5,a6,a7)       __PBT_PARAMS_6(a1,a2,a3,a4,a5,a6), __PBT_ARG_TYPE a7 __PBT_ARG_NAME a7
#define __PBT_PARAMS_8(a1,a2,a3,a4,a5,a6,a7,a8)    __PBT_PARAMS_7(a1,a2,a3,a4,a5,a6,a7), __PBT_ARG_TYPE a8 __PBT_ARG_NAME a8
#define __PBT_PARAMS_9(a1,a2,a3,a4,a5,a6,a7,a8,a9) __PBT_PARAMS_8(a1,a2,a3,a4,a5,a6,a7,a8), __PBT_ARG_TYPE a9 __PBT_ARG_NAME a9
#define __PBT_PARAMS_10(a1,a2,a3,a4,a5,a6,a7,a8,a9,a10) __PBT_PARAMS_9(a1,a2,a3,a4,a5,a6,a7,a8,a9), __PBT_ARG_TYPE a10 __PBT_ARG_NAME a10
#define __PBT_PARAMS_0()
#define PBT_PARAMS(...) __PBT_CONCAT(__PBT_PARAMS_, PBT_ARG_COUNT(__VA_ARGS__))(__VA_ARGS__)

/* add_RNG's pbt_tag(...) list: "pbt_tag(gen1, "name1"), pbt_tag(gen2, "name2"), ..." */
#define __PBT_TAGS_1(a1)            pbt_tag(__PBT_ARG_GEN a1, __PBT_STRINGIZE(__PBT_ARG_NAME a1))
#define __PBT_TAGS_2(a1,a2)         __PBT_TAGS_1(a1), pbt_tag(__PBT_ARG_GEN a2, __PBT_STRINGIZE(__PBT_ARG_NAME a2))
#define __PBT_TAGS_3(a1,a2,a3)      __PBT_TAGS_2(a1,a2), pbt_tag(__PBT_ARG_GEN a3, __PBT_STRINGIZE(__PBT_ARG_NAME a3))
#define __PBT_TAGS_4(a1,a2,a3,a4)   __PBT_TAGS_3(a1,a2,a3), pbt_tag(__PBT_ARG_GEN a4, __PBT_STRINGIZE(__PBT_ARG_NAME a4))
#define __PBT_TAGS_5(a1,a2,a3,a4,a5)             __PBT_TAGS_4(a1,a2,a3,a4), pbt_tag(__PBT_ARG_GEN a5, __PBT_STRINGIZE(__PBT_ARG_NAME a5))
#define __PBT_TAGS_6(a1,a2,a3,a4,a5,a6)          __PBT_TAGS_5(a1,a2,a3,a4,a5), pbt_tag(__PBT_ARG_GEN a6, __PBT_STRINGIZE(__PBT_ARG_NAME a6))
#define __PBT_TAGS_7(a1,a2,a3,a4,a5,a6,a7)       __PBT_TAGS_6(a1,a2,a3,a4,a5,a6), pbt_tag(__PBT_ARG_GEN a7, __PBT_STRINGIZE(__PBT_ARG_NAME a7))
#define __PBT_TAGS_8(a1,a2,a3,a4,a5,a6,a7,a8)    __PBT_TAGS_7(a1,a2,a3,a4,a5,a6,a7), pbt_tag(__PBT_ARG_GEN a8, __PBT_STRINGIZE(__PBT_ARG_NAME a8))
#define __PBT_TAGS_9(a1,a2,a3,a4,a5,a6,a7,a8,a9) __PBT_TAGS_8(a1,a2,a3,a4,a5,a6,a7,a8), pbt_tag(__PBT_ARG_GEN a9, __PBT_STRINGIZE(__PBT_ARG_NAME a9))
#define __PBT_TAGS_10(a1,a2,a3,a4,a5,a6,a7,a8,a9,a10) __PBT_TAGS_9(a1,a2,a3,a4,a5,a6,a7,a8,a9), pbt_tag(__PBT_ARG_GEN a10, __PBT_STRINGIZE(__PBT_ARG_NAME a10))
#define __PBT_TAGS_0()
#define PBT_TAGS(...) __PBT_CONCAT(__PBT_TAGS_, PBT_ARG_COUNT(__VA_ARGS__))(__VA_ARGS__)

/* call-site unpack: "__pbt_arg_value(type1, get_tag("name1")), ..." */
#define __PBT_GET_RNG_1(a1)          __pbt_arg_value(__PBT_ARG_TYPE a1, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a1)))
#define __PBT_GET_RNG_2(a1,a2)       __PBT_GET_RNG_1(a1), __pbt_arg_value(__PBT_ARG_TYPE a2, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a2)))
#define __PBT_GET_RNG_3(a1,a2,a3)    __PBT_GET_RNG_2(a1,a2), __pbt_arg_value(__PBT_ARG_TYPE a3, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a3)))
#define __PBT_GET_RNG_4(a1,a2,a3,a4) __PBT_GET_RNG_3(a1,a2,a3), __pbt_arg_value(__PBT_ARG_TYPE a4, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a4)))
#define __PBT_GET_RNG_5(a1,a2,a3,a4,a5)             __PBT_GET_RNG_4(a1,a2,a3,a4), __pbt_arg_value(__PBT_ARG_TYPE a5, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a5)))
#define __PBT_GET_RNG_6(a1,a2,a3,a4,a5,a6)          __PBT_GET_RNG_5(a1,a2,a3,a4,a5), __pbt_arg_value(__PBT_ARG_TYPE a6, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a6)))
#define __PBT_GET_RNG_7(a1,a2,a3,a4,a5,a6,a7)       __PBT_GET_RNG_6(a1,a2,a3,a4,a5,a6), __pbt_arg_value(__PBT_ARG_TYPE a7, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a7)))
#define __PBT_GET_RNG_8(a1,a2,a3,a4,a5,a6,a7,a8)    __PBT_GET_RNG_7(a1,a2,a3,a4,a5,a6,a7), __pbt_arg_value(__PBT_ARG_TYPE a8, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a8)))
#define __PBT_GET_RNG_9(a1,a2,a3,a4,a5,a6,a7,a8,a9) __PBT_GET_RNG_8(a1,a2,a3,a4,a5,a6,a7,a8), __pbt_arg_value(__PBT_ARG_TYPE a9, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a9)))
#define __PBT_GET_RNG_10(a1,a2,a3,a4,a5,a6,a7,a8,a9,a10) __PBT_GET_RNG_9(a1,a2,a3,a4,a5,a6,a7,a8,a9), __pbt_arg_value(__PBT_ARG_TYPE a10, get_tag(__PBT_STRINGIZE(__PBT_ARG_NAME a10)))
#define __PBT_GET_RNG_0()
#define PBT_GET_RNG(...) __PBT_CONCAT(__PBT_GET_RNG_, PBT_ARG_COUNT(__VA_ARGS__))(__VA_ARGS__)

/* for the case of no additional args */
#define __PBT_CALL_ARGS_0(...)
#define __PBT_CALL_ARGS_1(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_2(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_3(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_4(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_5(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_6(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_7(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_8(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_9(...) , PBT_GET_RNG(__VA_ARGS__)
#define __PBT_CALL_ARGS_10(...) , PBT_GET_RNG(__VA_ARGS__)
#define PBT_CALL_ARGS(...) __PBT_CONCAT(__PBT_CALL_ARGS_, PBT_ARG_COUNT(__VA_ARGS__))(__VA_ARGS__)

#define __PBT_RNG_BODY_0(...)
#define __PBT_RNG_BODY_1(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_2(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_3(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_4(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_5(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_6(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_7(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_8(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_9(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define __PBT_RNG_BODY_10(...) add_RNG(PBT_ARG_COUNT(__VA_ARGS__), PBT_TAGS(__VA_ARGS__));
#define PBT_RNG_BODY(...) __PBT_CONCAT(__PBT_RNG_BODY_, PBT_ARG_COUNT(__VA_ARGS__))(__VA_ARGS__)

#define ARG(type, name, gen) (type, name, gen)
#define STATE_TRANSITION_T(ret, func, ...)                                           \
    static void __##func##_rng(PBT_Test* pbt_private_test) { PBT_RNG_BODY(__VA_ARGS__) }              \
    static ret __##func##_sut(PBT_Test* pbt_private_test, PBT_Model_Test* __pbt_model)                \
    { return func(__pbt_model->sut PBT_CALL_ARGS(__VA_ARGS__)); }                               \
    static ret __##func##_abst(PBT_Test* pbt_private_test, PBT_Model_Test* __pbt_model)               \
    { return abst_##func(__pbt_model->model PBT_CALL_ARGS(__VA_ARGS__)); }                      \





/***************************************************************
 multi-threading marcos
 **************************************************************/
#define RECORD_STATE(sut, model) \
_Static_assert(__builtin_types_compatible_p(typeof(sut), typeof(model)), "RECORD_STATE: sut and model recordings must be the same type"); \
if (pbtPrivateMulti) \
{   if (pbt_private_mode == Mode_SUT) { PBT_MultiInfo* _multi = (PBT_MultiInfo*)pbtPrivateMulti;\
    M_Sequence* s = &_multi->seq[_multi->seq_idx]; s->state_type = pbt_elem_type(pbt_private_mode == Mode_SUT ? sut : model);         \
    s->state_record = pbti_arena_request(&_multi->arena, sizeof(pbt_private_mode == Mode_SUT ? sut : model));                         \
    s->record_size = sizeof(pbt_private_mode == Mode_SUT ? sut : model);                                                            \
    memcpy(s->state_record, (pbt_private_mode == Mode_SUT ? &sut : &model), sizeof(pbt_private_mode == Mode_SUT ? sut : model));}   \
    else if (pbt_private_mode == Mode_Model) { PBT_Multi_Model* _multi = (PBT_Multi_Model*)pbtPrivateMulti;                                 \
    PBT_Step* s = &_multi->seq[_multi->count];                                                                                      \
    s->model_state = pbti_arena_request(&_multi->arena, sizeof(pbt_private_mode == Mode_SUT ? sut : model));                           \
    memcpy(s->model_state, (pbt_private_mode == Mode_SUT ? &sut : &model), sizeof(pbt_private_mode == Mode_SUT ? sut : model));}    \
    else assert(0 && "[PBT_ERROR] state not recognized with multi thread check\n");}



#define NO_PRE_COND 1
#define PRE_COND_M(model_cond, sut_cond) if (pbt_private_mode == Mode_SUT) \
{ if (!(sut_cond)) { *pbt_private_ret = Ret_Pre_Cond_Failed; return;} }                                   \
else { if (!(model_cond)) { *pbt_private_ret = Ret_Pre_Cond_Failed; return;}}

#define MULTI_IF(model_cond, sut_cond) if ((pbt_private_mode == Mode_SUT && (sut_cond)) || (pbt_private_mode != Mode_SUT && (model_cond)))
#define MULTI_ELIF(model_cond, sut_cond) else if ((pbt_private_mode == Mode_SUT && (sut_cond)) || (pbt_private_mode != Mode_SUT && (model_cond)))

#define ABST(function) pbt_private_mode == Mode_SUT   ? 0 : function
#define ABST_ACTION(action) if (pbt_private_mode != Mode_SUT) action
#define SUT(function)  pbt_private_mode == Mode_Model ? 0 : function
#define SUT_ACTION(action)  if (pbt_private_mode != Mode_Model) action

#define _add_Thread_Info(start, max, ...) pbt_add_thread_info(pbt_private_test->state_machine, start, max)
#define add_Thread_Info(...) _add_Thread_Info(__VA_ARGS__, 0)
void pbt_add_thread_info(PBT_Test* test, const u8 start, const u8 max);

#define STATE_MACHINE_SEQUENCE_SCALE 5
#define STATE_MACHINE_SEQUENCE_MIN   10

#include <pthread.h>
#define MULTI_THREAD_GEN         300
#define MULTI_THREAD_TRANSITIONS 100
#define MAX_ARGS 16



typedef struct
{
    // timing unit, for consistent timing across multi-cores
    struct timespec start, end;

    u8 function_idx;
    u8 rng_count;
    u16 record_size;
    u8 thread_idx;
    u16* rng_idx;

    PBT_Elem_Type state_type;
    void* state_record;
} M_Sequence;

typedef struct PBT_MultiInfo
{
    Mini_Arena arena;
    u32 seq_idx;
    M_Sequence seq[MULTI_THREAD_TRANSITIONS];
} PBT_MultiInfo;


#define MAX_THREADS 8
enum
{
    THREADS_SETUP       = (1<<0),
    ALL_THREADS_WAITING = (1<<1),
    ALL_THREADS_LAUCHED = (1<<2),

    MULTI_THREAD_TEST   = (1<<3),

    MULTI_TESTING_ACTIVE = (1<<7),
};
typedef struct
{
    u8 flags;
    u8 worker_checkin;
    u8 worker_count;
    u16 check_count;

    PBT_Test* test;
    PBT_Model_Test* mTest;

    u32* pre_cond_failed;
    u32* transition_hit;

    pthread_mutex_t lock;
    pthread_cond_t workers_go;
    pthread_cond_t main_go;


    PBT_MultiInfo* multi_Info[MAX_THREADS];

} PBT_Shared;

typedef struct
{
    PBT_Shared* shared;
    u8 thread_idx;
} Worker_Info;



static u32 pbti_next_transition(PBT_Test* test, PBT_State_Machine* sm, const u8 testing_state);
void* pbti_smm_worker_test(void* _info)
{
    Worker_Info* info   = (Worker_Info*)_info;
    const u8 thread_idx = info->thread_idx;
    PBT_Shared* shared  = info->shared;

    PBT_Test* test          = pbti_smm_test_copy(shared->test);
    PBT_State_Machine* sm = test->state_machine;

    PBT_Tag_Value tag_value[test->tag_count ? test->tag_count : 1];
    test->tag_value = tag_value;

    PBT_Generator** generator = sm->gen;
    for (u32 i = 0 ; i < test->tag_count; ++i)
    {
        tag_value[i].tag  = test->gen_Tag[i].tag;
        tag_value[i].misc = generator[i]->gen_Buffer;
    }

    u16 gen_index[test->tag_count -sm->setup_rng_count ? test->tag_count -sm->setup_rng_count : 1]; // index's for the current rng call
    for (u32 i = 0; i < test->tag_count -sm->setup_rng_count; ++i)
        gen_index[i] = 0;

    u32 pre_cond_failed[sm->transition_count];
    memset(pre_cond_failed, 0, sizeof(pre_cond_failed));
    u32 transition_count[sm->transition_count];
    memset(transition_count, 0, sizeof(transition_count));

    pthread_mutex_lock(&shared->lock);
    while (shared->flags & THREADS_SETUP)
    {
        // printf("checkin: %hhu, worker_count: %hhu, waiting thread %hu\n", (u8)(shared->worker_checkin), shared->worker_count, thread_idx);
        if (++shared->worker_checkin == shared->worker_count)
        {
            shared->flags |= ALL_THREADS_WAITING;
            pthread_cond_signal(&shared->main_go);
            // printf("send sign\n");
        }


        pthread_cond_wait(&shared->workers_go, &shared->lock);
    }

    // printf("launch thread %hu\n", thread_idx);
    if (++shared->worker_checkin == shared->worker_count)
    {
        shared->flags |= (THREADS_SETUP | ALL_THREADS_LAUCHED);
        shared->worker_checkin = 0;
    }
    pthread_mutex_unlock(&shared->lock);


    while (shared->flags & MULTI_TESTING_ACTIVE)
    {
        // Initialise first multi_Info
        PBT_MultiInfo* mInfo = (PBT_MultiInfo*)pbti_arena_with_struct_init(sizeof(PBT_MultiInfo), _1MiB);

        // assigning the new sut pointer
        sm->m_test.sut = shared->mTest->sut;

        if (shared->multi_Info[thread_idx] != NULL)
        {
            printf(PBT_RED "[PBT_ERROR] shared->multi_Info[%hhu] != NULL\n", thread_idx);
            assert(0);
            return NULL;
        }
        shared->multi_Info[thread_idx] = mInfo;

        u32 step        = 0;

        u32 transition;
        u8 safety;

        while (step < MULTI_THREAD_TRANSITIONS)
        {
            safety = 0;
            assert(step == mInfo->seq_idx);
            M_Sequence* seq = &mInfo->seq[mInfo->seq_idx];
            SM_Return sm_ret = Ret_Passed;

            PBT_State_Function* f;
            do
            {
                sm_ret = Ret_Passed;
                if (safety > 100)
                {
                    PBT_ERROR("loop safety hit in multi-threaded test transition generation\n" PBT_RESET);
                    assert(0);
                }
                else if (safety++ > 0) // recording the failed state transition
                    pre_cond_failed[transition]++;

                transition = pbti_next_transition(test, sm, Mode_SUT);

                f = &sm->transition[transition];

                // record rdtsc values at the start and end of the transition call
                clock_gettime(CLOCK_MONOTONIC, &seq->start);
                f->transition(test, shared->mTest, &sm_ret, Sequence_Testing, Mode_SUT, mInfo);
                clock_gettime(CLOCK_MONOTONIC, &seq->end);
            }
            while (sm_ret != Ret_Passed);

            transition_count[transition]++;

            // record the state-transition
            seq->function_idx = transition;
            seq->thread_idx   = thread_idx;

            // advancing the rng index's and record the gen_index's
            seq->rng_idx = (u16*)pbti_arena_request(&mInfo->arena, sizeof(u16) *f->rng_count);

            u32 i = f->rng_start_index;
            while (i < f->rng_count + f->rng_start_index)
            {
                seq->rng_idx[seq->rng_count++] = gen_index[i -sm->setup_rng_count];
                if (++gen_index[i -sm->setup_rng_count] == MULTI_THREAD_GEN)
                    gen_index[i -sm->setup_rng_count] = 0;
                tag_value[i].misc = generator[i]->gen_Buffer +(generator[i]->elem_size *gen_index[i -sm->setup_rng_count]);
                i++;
            }

            step++;
            mInfo->seq_idx++;
        }
        pthread_mutex_lock(&shared->lock);
        // safety net if some threads have finished before all are launched
        while (!(shared->flags & ALL_THREADS_LAUCHED))
        {
            pthread_mutex_unlock(&shared->lock);
            // printf("Waiting!!\n");
            struct timespec ts = { .tv_sec = 0, .tv_nsec = 50 }; // 50 n
            nanosleep(&ts, NULL);
            pthread_mutex_lock(&shared->lock);
        }

        while (shared->flags & THREADS_SETUP)
        {
            if (++shared->worker_checkin == shared->worker_count)
            {
                shared->flags |= ALL_THREADS_WAITING;
                pthread_cond_signal(&shared->main_go);
            }
            // printf("thread %hhu finished and waiting\n", thread_idx);
            pthread_cond_wait(&shared->workers_go, &shared->lock);
        }
        if (++shared->worker_checkin == shared->worker_count)
        {
            shared->flags |= (THREADS_SETUP | ALL_THREADS_LAUCHED);
            shared->worker_checkin = 0;
        }
        pthread_mutex_unlock(&shared->lock);
        // printf("go thread %hhu\n", thread_idx);
    }

    pthread_mutex_lock(&shared->lock);
    for (u8 i = 0; i< sm->transition_count; ++i)
    {
        shared->pre_cond_failed[i] += pre_cond_failed[i];
        shared->transition_hit[i]  += transition_count[i];
    }
    pthread_mutex_unlock(&shared->lock);

    pbti_test_free_copy(test);

    // printf("thread %hhu ending\n", thread_idx);
    return NULL;
}

#include <unistd.h>
static void pbti_smm_multi_csv_test(PBT_MultiInfo** info, const u8 thread_count)
{
    char path[] = "multi_test_XXXXXX";
    i32 fd      = mkstemp(path);

    dprintf(fd, "START1,END1,FUNC1,STATE1,,START2,END2,FUNC2,STATE2\n");
    for (u32 seq = 0; seq < MULTI_THREAD_TRANSITIONS; ++seq)
    {
        for (u8 i = 0; i < thread_count; ++i)
        {
            M_Sequence* s = &info[i]->seq[seq];
            dprintf(fd, "%s%ld.%ld,%ld.%ld,%hhu,", i == 0? "": ",", s->start.tv_sec, s->start.tv_nsec, s->end.tv_sec, s->end.tv_nsec, s->function_idx);
            if (s->function_idx == 0)
                dprintf(fd, "%lu,", *(u64*)s->state_record);
            else
                dprintf(fd, ",");
        }
        dprintf(fd, "\n");
    }
    close(fd);
}


typedef struct
{
    PBT_MultiInfo* info[MAX_THREADS];
    u32 check_number;
    u8 thread_count;
} Check_Test;

enum
{
    SEQUENCE_FAILED = (1<<0),
};

typedef struct
{
    PBT_Test* test;
    Check_Test* tests;


    u32 count;
    u32 max;
    u32 failed_idx;
    u16 failed_to_check;
    u8 flags;

    pthread_mutex_t lock;
    pthread_cond_t cond;

} Check_Thread_Shared;

static inline b8 pbti_smm_timespec_lt(const struct timespec* a, const struct timespec* b)
{
    if (a->tv_sec != b->tv_sec)
        return a->tv_sec < b->tv_sec;
    return a->tv_nsec < b->tv_nsec;
}

static inline b8 pbti_smm_sequence_overlap(const M_Sequence* a, const M_Sequence* b)
{
    return (pbti_smm_timespec_lt(&b->start, &a->end) && pbti_smm_timespec_lt(&a->start, &b->end));
}

typedef struct
{
    M_Sequence* s;
    u8 thread_idx;
} Step_Candidate;
/*
    checks the next steps for options, if they are in flight during the next soonest step
    out_step will contain the possible steps to check
    ret = count
*/
typedef struct
{
    M_Sequence* thread_call_info;
    void* model_state;
} PBT_Step;

typedef struct
{
    Mini_Arena arena;
    u32 count;
    u32 max;
    PBT_Step* seq;
} PBT_Multi_Model;

static inline u8 pbti_smm_inFlight_with(const Check_Test* test, const M_Sequence* s, M_Sequence** out_seq)
{
    u8 count = 0;

    b8 thread_exhausted[test->thread_count];
    memset(thread_exhausted, 0, sizeof(thread_exhausted));
    thread_exhausted[s->thread_idx] = true;
    u8 thread_exhausted_count = 1;

    for (u32 step = 0; step < MULTI_THREAD_TRANSITIONS; ++step)
    {
        for (u32 i = 0; i < test->thread_count; ++i)
        {
            if (thread_exhausted[i])
                continue;

            M_Sequence* s2 = &test->info[i]->seq[step];
            assert(s2 != s);
            if (pbti_smm_sequence_overlap(s, s2))
            {
                out_seq[count++] = s2;
                thread_exhausted[i] = true;
                thread_exhausted_count++;
            }
            else if (pbti_smm_timespec_lt(&s->end, &s2->start))
            {
                thread_exhausted[i] = true;
                thread_exhausted_count++;
            }
        }

        if (thread_exhausted_count == test->thread_count)
            break;

    }

    return count;
}

static inline u8 pbti_smm_step_candidates(const Check_Test* test, u32* advancement, Step_Candidate* out_step)
{
    u8 count = 0;
    for (u8 i = 0; i < test->thread_count; ++i)
    {
        if (advancement[i] == MULTI_THREAD_TRANSITIONS)
            continue; // this thread's sequence is exhausted

        // potential candidate = i
        const struct timespec* i_start = &test->info[i]->seq[advancement[i]].start;

        // checking if any other thread has a next transition that fully ends before i starts
        b8 candidate_valid = false;
        for (u8 j = 0; j < test->thread_count; ++j)
        {
            if (j == i || advancement[j] == MULTI_THREAD_TRANSITIONS)
                continue;

            if (pbti_smm_timespec_lt(&test->info[j]->seq[advancement[j]].end, i_start))
            {
                candidate_valid = true;
                break;
            }
        }

        if (!candidate_valid)
            out_step[count++] = (Step_Candidate)
        {
            &test->info[i]->seq[advancement[i]], i
        };
    }
    assert(count > 0 && "ERROR logic breaks all transition and max\n");

    return count;
}




static inline void pbti_smm_model_destory(PBT_State_Machine* sm, PBT_Model_Test* m)
{
    sm->between(m, Mode_Model);
    if (sm->after)
        sm->after(m, Mode_Model);
}

enum PBT_ENUM_BASE(u8)
{
    Pre_Condition_Failed,
    Stateless_Step,
    States_Match,
    States_Dont_Match,
    No_State_Check,
};

static inline u8 pbti_smm_state_check(const PBT_Multi_Model* model, const M_Sequence* sut)
{
    PBT_Step* step = &model->seq[model->count];
    if (step->model_state == NULL)
    {
        assert(sut->state_record == NULL);
        return Stateless_Step;
    }
    else if (memcmp(step->model_state, sut->state_record, sut->record_size) == 0)
        return States_Match;
    else
        return States_Dont_Match;
}

static inline u8 pbti_smm_inc_model(PBT_Test* test, PBT_State_Machine* sm, PBT_Generator** generator, PBT_Tag_Value* tag_value, PBT_Model_Test* mTest, PBT_Multi_Model* mInfo, const M_Sequence* s)
{
    const PBT_State_Function* transition = &sm->transition[s->function_idx];

    u8 rng_idx = 0;
    u32 rng = transition->rng_start_index;
    while (rng < transition->rng_count + transition->rng_start_index)
    {
        tag_value[rng].misc = generator[rng]->gen_Buffer +(generator[rng]->elem_size *s->rng_idx[rng_idx++]);
        rng++;
    }

    SM_Return sm_ret = Ret_Passed;
    transition->transition(test, mTest, &sm_ret, Sequence_Testing, Mode_Model, mInfo);

    if (mInfo)
        mInfo->seq[mInfo->count].thread_call_info = (M_Sequence*)s;

    if (sm_ret == Ret_Pre_Cond_Failed)
        return Pre_Condition_Failed;
    else
        return mInfo ? pbti_smm_state_check(mInfo, s) : No_State_Check;
}

static inline PBT_Model_Test pbti_smm_model_checkpoint(PBT_Test* test, PBT_State_Machine* sm, PBT_Tag_Value* tag_value, const PBT_Multi_Model* info, PBT_Multi_Model** out_cpy, const Check_Test* thread_test)
{
    PBT_Multi_Model* cpy = NULL;
    if (out_cpy != NULL)
    {
        cpy = (PBT_Multi_Model*)pbti_arena_with_struct_init(sizeof(PBT_Multi_Model) +sizeof(PBT_Step) *(thread_test->thread_count*MULTI_THREAD_TRANSITIONS), _1MiB);
        cpy->max = thread_test->thread_count *MULTI_THREAD_TRANSITIONS;
        cpy->seq = (PBT_Step*)(cpy +1);
        *out_cpy = cpy;
    }


    PBT_Model_Test mTest;
    PBT_Generator** generator = sm->gen;

    // set up
    for (u32 i = 0; i < sm->setup_rng_count; ++i)
        tag_value[i].misc = generator[i]->gen_Buffer + (generator[i]->elem_size *thread_test->check_number);

    SM_Return sm_ret = Ret_Passed;
    sm->setup(test, &mTest, &sm_ret, Sequence_Testing, Mode_Model);
    assert(sm_ret == Ret_Passed);

    // fast path for first step
    if (info == NULL)
        return mTest;

    // replay model
    for (u32 i = 0; i < info->count; ++i)
    {
        switch (pbti_smm_inc_model(test, sm, generator, tag_value, &mTest, cpy, info->seq[i].thread_call_info))
        {
        case Pre_Condition_Failed:
        case States_Dont_Match:
            assert(0);
            break;

        case States_Match:
        case Stateless_Step:
        {
            // test to make sure it's copying the same state
            if (cpy)
            {
                PBT_Step* oj = &info->seq[i];
                PBT_Step* cp = &cpy->seq[i];

                if (oj->thread_call_info != cp->thread_call_info)
                {
                    printf("[PBT_ERROR] reply function not achieving the same results\n");
                    assert(0);
                }
                else if (oj->model_state && cp->model_state)
                {
                    if (memcmp(oj->model_state, cp->model_state, oj->thread_call_info->record_size) != 0)
                    {
                        printf("[PBT_ERROR] reply function not achieving the same state records\n");
                        assert(0);
                    }
                }
                else if ((oj->model_state == NULL && cp->model_state) || (oj->model_state && cp->model_state == NULL))
                {
                    printf("[PBT_ERROR] reply function not achieving the same state records\n");
                    assert(0);

                }
            }
            cpy->count++;
        }
        break;

        default:
            assert(0);
        }

    }

    return mTest;
}


enum
{
    MULTI_PASSED   = (1<<0),
    MULTI_ASSIGNED = (1<<1),
    MULTI_GIVE_UP  = (1<<2),
};

#define DEPTHTRY_GIVEUP 1000

typedef struct
{
    u16 depth;
    u16 depth_try;
    u16 furthest;
    u8 flags;
    b8 furthest_seq_owned; // false while furthest_seq still points at the embedded default inside this struct's own allocation

    u32 thread_seq_index[MAX_THREADS];
    PBT_Multi_Model* furthest_seq;
} Multi_Run_Log;

static b8 pbti_smm_multi_seq_check(PBT_Test* test, PBT_State_Machine* sm, const Check_Test* thread_test, const PBT_Multi_Model* _info, PBT_Tag_Value* tag_value, const u32 depth, u32* thread_seq_index, Multi_Run_Log* run_log)
{
    if (depth == thread_test->thread_count *MULTI_THREAD_TRANSITIONS)
        return true;
    else if (run_log->flags & MULTI_GIVE_UP)
        return false;

    if (run_log->depth < depth)
    {
        run_log->depth     = depth;
        run_log->depth_try = 0;
    }
    else if (run_log->depth == depth)
    {
        if (++run_log->depth_try == DEPTHTRY_GIVEUP)
        {
            run_log->flags |= MULTI_GIVE_UP;
            return false;
        }
    }


    Step_Candidate option[thread_test->thread_count];
    PBT_Multi_Model* mInfo;

    const u8 count = pbti_smm_step_candidates(thread_test, thread_seq_index, option);

    for (u8 try_step = 0; try_step < count && !(run_log->flags & MULTI_GIVE_UP); ++try_step)
    {
        PBT_Model_Test try_m = pbti_smm_model_checkpoint(test, sm, tag_value, _info, &mInfo, thread_test);
        const M_Sequence* s = option[try_step].s;

        b8 found = false;
        switch (pbti_smm_inc_model(test, sm, sm->gen, tag_value, &try_m, mInfo, s))
        {
        // failed states
        case Pre_Condition_Failed:
        case States_Dont_Match:
            break;

        case States_Match:
        {
            // states match and advance
            mInfo->count++;
            thread_seq_index[option[try_step].thread_idx]++;

            found = pbti_smm_multi_seq_check(test, sm, thread_test, mInfo, tag_value, depth +1, thread_seq_index, run_log);
            if (!found)
            {
                mInfo->count--;
                thread_seq_index[option[try_step].thread_idx]--;
            }
        }
        break;

        case Stateless_Step:
        {
            // explore this step as next
            mInfo->count++;
            thread_seq_index[option[try_step].thread_idx]++;

            found = pbti_smm_multi_seq_check(test, sm, thread_test, mInfo, tag_value, depth +1, thread_seq_index, run_log);
            if (!found)
            {
                mInfo->count--;
                thread_seq_index[option[try_step].thread_idx]--;
            }
        }
        break;

        default:
        {
            printf(PBT_RED "[PBT_ERROR] unknown state in inc_model ret\n" PBT_RESET);
            assert(0);
            return false;
        }
        }

        pbti_smm_model_destory(sm, &try_m);
        pbti_arena_with_struct_destroy(mInfo, sizeof(PBT_Multi_Model) +sizeof(PBT_Step) *(thread_test->thread_count*MULTI_THREAD_TRANSITIONS));

        if (found)
        {
            run_log->flags |= true;
            return true;
        }
    }

    if (depth > run_log->furthest)
    {
        run_log->furthest = depth;
        if (run_log->furthest_seq_owned)
            pbti_arena_with_struct_destroy(run_log->furthest_seq, sizeof(PBT_Multi_Model) +sizeof(PBT_Step) *(thread_test->thread_count*MULTI_THREAD_TRANSITIONS));


        // replay and save furthest
        PBT_Model_Test t = pbti_smm_model_checkpoint(test, sm, tag_value, _info, &run_log->furthest_seq, thread_test);
        pbti_smm_model_destory(sm, &t);
        run_log->furthest_seq_owned = true;
        memcpy(run_log->thread_seq_index, thread_seq_index, sizeof(u32)* thread_test->thread_count);
    }

    return false;
}


static inline void pbti_smm_print_state_record(const M_Sequence* s)
{
    if (s->state_record == NULL)
        return;

    switch (s->state_type)
    {
    case PBT_Elem_i64:
        printf("%ld", *(i64*)s->state_record);
        break;
    case PBT_Elem_i32:
        printf("%d", *(i32*)s->state_record);
        break;
    case PBT_Elem_i16:
        printf("%hd", *(i16*)s->state_record);
        break;
    case PBT_Elem_i8:
        printf("%hhd", *(i8*)s->state_record);
        break;

    case PBT_Elem_f64:
        printf("%f", *(f64*)s->state_record);
        break;
    case PBT_Elem_f32:
        printf("%f", (f64)*(f32*)s->state_record);
        break;

    case PBT_Elem_u64:
        printf("%lu", *(u64*)s->state_record);
        break;
    case PBT_Elem_u32:
        printf("%u", *(u32*)s->state_record);
        break;
    case PBT_Elem_u16:
        printf("%hu", *(u16*)s->state_record);
        break;
    case PBT_Elem_u8:
        printf("%hhu", *(u8*)s->state_record);
        break;

    case PBT_Elem_b8:
        printf("%s", *(b8*)s->state_record ? "true" : "false");
        break;
    case PBT_Elem_Char:
        printf("'%c'", *(char*)s->state_record);
        break;
    case PBT_Elem_String:
        printf("\"%s\"", *(char**)s->state_record);
        break;

    case PBT_Elem_Void:
        printf("(void)");
        break;

    case PBT_Elem_Unknown:
    case PBT_Elem_Count:
    default:
        printf("?");
        break;
    }
}
static const char* thread_color[8] =
{
    "\033[34m", // blue
    "\033[32m", // green
    "\033[31m", // red
    "\033[35m", // magenta
    "\033[36m", // cyan
    "\033[33m", // yellow
    "\033[37m", // white
    "\033[90m", // bright black/gray
};
static inline void pbti_arg_print(const u32 func_len, const u32 arg_len, char* buffer);
static inline void pbti_smm_print_sequence(PBT_Test* test, PBT_State_Machine* sm, const M_Sequence* s)
{
    char args_str[MAX_ARG_STR];
    u32 arg_str_len = 0;
    args_str[0]     = '\0';

    PBT_State_Function* f = &sm->transition[s->function_idx];
    u8 rng_idx = 0;
    for (u32 i = f->rng_start_index; i < f->rng_start_index + f->rng_count; ++i)
    {
        pbt_generator_get_value(test->gen_Tag[i].gen_info, sm->gen[i]->gen_Buffer +(sm->gen[i]->elem_size *s->rng_idx[rng_idx++]), &arg_str_len, args_str);
        arg_str_len += snprintf(args_str +arg_str_len, MAX_ARG_STR, "%s", i +1 < f->rng_start_index + f->rng_count ? ", " : "");
    }
    printf("%s%s", thread_color[s->thread_idx], f->name);
    pbti_arg_print(strlen(f->name), arg_str_len, args_str);

    printf(" -> ");
    pbti_smm_print_state_record(s);
    printf(PBT_RESET"\n");
}


void* pbti_smm_multi_check(void* _info)
{
    Check_Thread_Shared* shared = (Check_Thread_Shared*)_info;

    PBT_Test* test          = pbti_smm_test_copy(shared->test);
    PBT_State_Machine* sm = test->state_machine;

    PBT_Tag_Value tag_value[test->tag_count ? test->tag_count : 1];
    test->tag_value = tag_value;

    for (u32 i = 0 ; i < test->tag_count; ++i)
    {
        tag_value[i].tag  = test->gen_Tag[i].tag;
        tag_value[i].misc = sm->gen[i]->gen_Buffer;
    }

    u32 seq_check = 0;
    Check_Test* check_test;
    PBT_Model_Test model;
    Multi_Run_Log* log = NULL;
    while (seq_check < shared->max)
    {
        pthread_mutex_lock(&shared->lock);
        assert(seq_check <= shared->count);
        while (seq_check == shared->count)
            pthread_cond_wait(&shared->cond, &shared->lock);

        check_test = &shared->tests[seq_check++];
        pthread_mutex_unlock(&shared->lock);

        log = (Multi_Run_Log*)PBT_REQUEST_MEMORY(sizeof(Multi_Run_Log) + sizeof(PBT_Multi_Model) +sizeof(PBT_Step) *(check_test->thread_count*MULTI_THREAD_TRANSITIONS));
        log->furthest_seq = (PBT_Multi_Model*)(log +1);

        u32 thread_seq_index[check_test->thread_count];
        memset(thread_seq_index, 0, sizeof(thread_seq_index));

        pbti_smm_multi_seq_check(test, sm, check_test, NULL, tag_value, 0, thread_seq_index, log);
        if (!(log->flags & MULTI_PASSED))
        {
            pthread_mutex_lock(&shared->lock);
            if (log->flags & MULTI_GIVE_UP)
            {
                shared->failed_to_check++;
                pthread_mutex_unlock(&shared->lock);
                printf("\r\033[K\ttest %u failed to be checked with %hhu threads ", seq_check, check_test->thread_count);
                fflush(stdout);
            }
            else
            {

                // printf("checks failed\n");
                shared->failed_idx = seq_check -1;
                shared->flags |= SEQUENCE_FAILED;
                pthread_mutex_unlock(&shared->lock);
                break;
            }
        }
        else
        {
            printf("\r\033[K\ttest %u passed with %hhu threads ", seq_check, check_test->thread_count);
            fflush(stdout);
        }

        if (log->furthest_seq_owned)
            pbti_arena_with_struct_destroy(log->furthest_seq, sizeof(PBT_Multi_Model) +sizeof(PBT_Step) *(check_test->thread_count*MULTI_THREAD_TRANSITIONS));
        PBT_FREE_MEMORY(log, sizeof(Multi_Run_Log) + sizeof(PBT_Multi_Model) +sizeof(PBT_Step) *(check_test->thread_count*MULTI_THREAD_TRANSITIONS));
        log = NULL;

        for (u8 i = 0; i < check_test->thread_count; ++i)
            pbti_arena_with_struct_destroy(check_test->info[i], sizeof(PBT_MultiInfo));
    }
    printf("\r\033[K\t");

    if (log)
    {
        printf("failure found after %u checks, w/ %hhu threads\n\n", seq_check, check_test->thread_count);

        char args_str[MAX_ARG_STR];
        u32 arg_str_len = 0;
        args_str[0]     = '\0';


        PBT_Multi_Model* m = log->furthest_seq;
        m->seq = (PBT_Step*)(m+1);

        Step_Candidate option[check_test->thread_count];
        const u8 count = pbti_smm_step_candidates(check_test, log->thread_seq_index, option);

        u8 pre_failure = 0;
        M_Sequence* s = NULL;
        while (pre_failure < m->count)
        {
            s = m->seq[pre_failure].thread_call_info;
            for (u8 i = 0; i < count; ++i)
                if (pbti_smm_sequence_overlap(s, option[i].s))
                    goto end_prefix_label;

            if (pre_failure == 0)
                printf("prefix:\n");
            pbti_smm_print_sequence(test, sm, s);
            ++pre_failure;
        }
end_prefix_label:

        printf("in parallel:\n");


        M_Sequence* printed[16];
        b8 printed_thread[check_test->thread_count];
        memset(printed_thread, 0, sizeof(printed_thread));
        u8 printed_count = 0;

        for (u8 i = 0; i < count; ++i)
        {
            s = option[i].s;
            M_Sequence* with[check_test->thread_count -1];
            const u8 inFlight_count = pbti_smm_inFlight_with(check_test, s, with);


            if (printed_count == 0 && !printed_thread[s->thread_idx])
            {
                printed[printed_count++] = s;
                putchar('\t');
                pbti_smm_print_sequence(test, sm, s);
                printed_thread[s->thread_idx] = true;
            }
            else
            {
                b8 print = true;
                for (u8 k = 0; k < printed_count; ++k)
                {
                    if (printed[k] == s)
                    {
                        print = false;
                        break;
                    }
                }
                if (print && !printed_thread[s->thread_idx])
                {
                    printed[printed_count++] = s;
                    putchar('\t');
                    pbti_smm_print_sequence(test, sm, s);

                    printed_thread[s->thread_idx] = true;
                }
            }

            for (u8 k = 0; k < inFlight_count; ++k)
            {
                assert(s != with[k]);
                b8 print = true;
                for (u8 p = 0; p < printed_count; ++p)
                {
                    if (printed[p] == with[k])
                    {
                        print = false;
                        break;
                    }
                }
                if (print && !printed_thread[with[k]->thread_idx])
                {
                    printed[printed_count++] = with[k];
                    putchar('\t');
                    pbti_smm_print_sequence(test, sm, with[k]);
                    printed_thread[with[k]->thread_idx] = true;
                }
            }

        }
        if (printed_count > 1)
            printf("\tnot interleavable!\n");
        else
            printf("\timpossible state choice!\n");




        for (u8 i = 0; i < check_test->thread_count; ++i)
            pbti_arena_with_struct_destroy(check_test->info[i], sizeof(PBT_MultiInfo));

        if (log->furthest_seq_owned)
            pbti_arena_with_struct_destroy(log->furthest_seq, sizeof(PBT_Multi_Model) +sizeof(PBT_Step) *(check_test->thread_count*MULTI_THREAD_TRANSITIONS));
        PBT_FREE_MEMORY(log, sizeof(Multi_Run_Log) + sizeof(PBT_Multi_Model) +sizeof(PBT_Step) *(check_test->thread_count*MULTI_THREAD_TRANSITIONS));
    }

    pbti_test_free_copy(test);


    return NULL;
}



#define REROLL_LIMIT 1000
#define DEFAULT_INIT_THREAD_COUNT 2
static inline void pbti_sm_between(PBT_State_Machine* sm, SM_Mode mode);
static inline void pbti_sm_test_destroy(PBT_Test* test, PBT_Generator** generators, Sequence* s, b8 testing);
static inline b8 pbti_state_machine_setup(PBT_Test* test, State_Gen gen_func, PBT_Print print,  u64 test_count, u8 flags, const char* info);
static void pbti_sm_rng_reroll(PBT_Test* test, PBT_Generator** generator, u16* gen_index, PBT_State_Function* function);
static void pbti_state_machine_run_multi(PBT_Test* test, State_Gen gen_func, PBT_Print print, const u64 test_count, const u8 flags, const char* info)
{
    if (!pbti_state_machine_setup(test, gen_func, print, test_count, flags, info))
        return;

    PBT_State_Machine* sm     = test->state_machine;
    PBT_Generator** generator = sm->gen;
    PBT_Tag_Value* tag_value  = test->tag_value;
    LOG("multi-threaded testing started\n");

    if (sm->starting_thread == 0)
        sm->starting_thread = DEFAULT_INIT_THREAD_COUNT;
    if (sm->max_thread == 0)
        sm->max_thread = MAX_THREADS;

    PBT_Shared shared = {THREADS_SETUP | MULTI_TESTING_ACTIVE, 0, sm->starting_thread, 0, test, &sm->m_test};
    pthread_t thread[MAX_THREADS];
    Worker_Info worker_info[MAX_THREADS];
    for (u8 i = 0; i < MAX_THREADS; ++i)
    {
        worker_info[i].shared     = &shared;
        worker_info[i].thread_idx = i;
    }

    u32* counts_buffer = (u32*)PBT_REQUEST_MEMORY(sizeof(u64) *sm->transition_count *2);
    shared.transition_hit  = counts_buffer;
    shared.pre_cond_failed = counts_buffer +sm->transition_count;


    PBT_MultiInfo* mInfo[MAX_THREADS] = {0};
    u8 mInfo_Threads = sm->starting_thread;

    // spin up the initial threads
    for (u8 i = 0; i < mInfo_Threads; ++i)
        pthread_create(&thread[i], NULL, pbti_smm_worker_test, &worker_info[i]);


    // checker thread
    pthread_t checker;
    Check_Thread_Shared checker_shared = {test, (Check_Test*)PBT_REQUEST_MEMORY(sizeof(Check_Test) *test_count), 0, test_count};
    pthread_create(&checker, NULL, pbti_smm_multi_check, &checker_shared);


    if (test->fp)
        fprintf(test->fp, "==========================================================\nMulti-Threaded State-Machine Test: %s\n\n", info);
    printf("==========================================================\nmulti-test: %s\n\n", info);


    b8 testing_passed = true;

    u32 check = 0;
    u32 rng_reroll_count = 0;
    u32 add_thread = test_count >> 1;
    while (1)
    {
        // wait for all the worker threads to be ready
        pthread_mutex_lock(&shared.lock);
        while (!(shared.flags & ALL_THREADS_WAITING))
        {
            // printf("waiting thread main\n");
            pthread_cond_wait(&shared.main_go, &shared.lock);
        }
        // printf("advance thread main\n");

        // saving previous test results for reviewing
        if (check != 0)
        {
            // printf("saving multi_Info's\n");
            for (u8 i = 0; i < shared.worker_count; ++i)
            {
                mInfo[i] = shared.multi_Info[i];
                shared.multi_Info[i] = NULL;
            }
            mInfo_Threads = shared.worker_count;
            pbti_sm_between(sm, Mode_SUT);

            // end out of the test
            if (check == test_count || !testing_passed)
            {
end_test_with_mutex_label:
                // if (!testing_passed)
                //     printf("ending early hceck: %u\n", check);
                // else
                //     printf("ending %u\n", check);

                // printf("kill thread\n");
                shared.flags &= ~(THREADS_SETUP | ALL_THREADS_WAITING | MULTI_TESTING_ACTIVE);
                pthread_cond_broadcast(&shared.workers_go);
                pthread_mutex_unlock(&shared.lock);

                if (sm->after)
                    sm->after(&sm->m_test, Mode_SUT);

                for (u8 i = 0; i < shared.worker_count; ++i)
                    pthread_join(thread[i], NULL);

                // printf("joined\n");
                break;
            }
        }

        if (check == add_thread && shared.worker_count < sm->max_thread)
        {
            // add half the remaining amount each time to add another thread up to max
            add_thread += ((test_count -check) >> 1);

            shared.flags &= ~(ALL_THREADS_WAITING);
            // printf("adding new thread %hhu at check %u\n", shared.worker_count, check);
            pthread_create(&thread[shared.worker_count], NULL, pbti_smm_worker_test, &worker_info[shared.worker_count]);
            shared.worker_count++;
            while (!(shared.flags & ALL_THREADS_WAITING))
            {
                // printf("waiting thread main\n");
                pthread_cond_wait(&shared.main_go, &shared.lock);
            }
            // printf("advance thread main\n");
        }

        // set up next test
        if (!(sm->sm_flags & PBT_ONE_TIME_SETUP) || check == 0)
        {
            SM_Return sm_ret = Ret_Passed;
            u32 rng_safety   = 0;
            // set up
            for (u32 i = 0; i < sm->setup_rng_count; ++i) // assigned set_up rng calls
                tag_value[i].misc = generator[i]->gen_Buffer + (generator[i]->elem_size *check);

            sm->setup(test, &sm->m_test, &sm_ret, Sequence_Testing, Mode_SUT);
            switch (sm_ret)
            {
            case Ret_Passed:
            { }
            break;

            case Ret_Rng_Reroll:
            {
                do
                {
                    pbti_sm_rng_reroll(test, generator, (u16*)&check, NULL);
                    sm->setup(test, &sm->m_test, &sm_ret, Sequence_Testing, Mode_SUT);
                }
                while (++rng_safety < REROLL_LIMIT && sm_ret == Ret_Rng_Reroll);
                if (sm_ret != Ret_Passed)
                {
                    PBT_ERROR("setup failed\n");
                    goto end_test_with_mutex_label;
                }
                else
                    rng_reroll_count += rng_safety;
            }
            break;

            default:
            {
                PBT_ERROR("setup failed\n");
                goto end_test_with_mutex_label;
            }
            }
        }


        shared.worker_checkin = 0;
        shared.flags         &= ~(THREADS_SETUP | ALL_THREADS_WAITING | ALL_THREADS_LAUCHED);


        // worker threads go
        pthread_cond_broadcast(&shared.workers_go);
        pthread_mutex_unlock(&shared.lock);


        // test last run
        if (check != 0)
        {
            // printf("sending to checker thread\n");
            pthread_mutex_lock(&checker_shared.lock);

            if (checker_shared.flags & SEQUENCE_FAILED)
            {
                testing_passed = false;
                for (u8 i = 0; i < mInfo_Threads; ++i)
                    pbti_arena_with_struct_destroy(mInfo[i], sizeof(PBT_MultiInfo));
            }
            else
            {
                Check_Test* t = &checker_shared.tests[checker_shared.count++];
                t->thread_count = mInfo_Threads;
                t->check_number = check -1;
                for (u8 i = 0; i < mInfo_Threads; ++i)
                    t->info[i] = mInfo[i];
            }

            pthread_cond_signal(&checker_shared.cond);
            pthread_mutex_unlock(&checker_shared.lock);
        }

        check++;
    }
    // either send the last check, or is sequence is failed help with destroying
    if (!testing_passed)
    {
        for (u8 i = 0; i < mInfo_Threads; ++i)
            pbti_arena_with_struct_destroy(mInfo[i], sizeof(PBT_MultiInfo));

        // printf("helping destroy, from %u to %u (2 extra already being destroyed in mainloop from mInfo)\n", checker_shared.failed_idx +1, checker_shared.count);
        for (u32 i = checker_shared.failed_idx +1; i < checker_shared.count; ++i)
        {
            Check_Test* t = &checker_shared.tests[i];
            for (u8 k = 0; k < t->thread_count; ++k)
                pbti_arena_with_struct_destroy(t->info[k], sizeof(PBT_MultiInfo));
        }
    }
    else
    {
        pthread_mutex_lock(&checker_shared.lock);
        Check_Test* t = &checker_shared.tests[checker_shared.count++];
        t->thread_count = mInfo_Threads;
        t->check_number = check -1;
        for (u8 i = 0; i < mInfo_Threads; ++i)
            t->info[i] = mInfo[i];

        pthread_cond_signal(&checker_shared.cond);
        pthread_mutex_unlock(&checker_shared.lock);
    }
    pthread_join(checker, NULL);

    if (!(checker_shared.flags & SEQUENCE_FAILED))
    {
        if (checker_shared.failed_to_check)
        {
            printf("ERROR: %u checks failed to be checked\n\t", checker_shared.failed_to_check);
            printf("\t(caused impossible loop state)\n\n\thowever, no failure was found in rest of the %u tests\n", check - checker_shared.failed_to_check);
        }
        else
        {
            printf("all check passed (checks-threads)\n\t");

            u32 counter = 1;
            u8 thread = checker_shared.tests[0].thread_count;
            for (u32 i = 1; i < checker_shared.count; ++i)
            {
                Check_Test* t = &checker_shared.tests[i];
                if (t->thread_count != thread)
                {
                    printf("%u-x%hhu, ", counter, thread);
                    thread = t->thread_count;
                    counter = 1;
                }
                else
                    counter++;
            }
            printf("%u-x%hhu\n", counter, thread);

            u32 transition_total = 0;
            for (u8 i = 0; i < sm->transition_count; ++i)
                transition_total += shared.transition_hit[i];

            printf("\n\t(%u sequences, with %u state-transitions total)\n\tstate-transitions:\n", check, transition_total);
            for (u8 i = 0; i < sm->transition_count; ++i)
            {
                printf("\t- %s (%0.2f%%)", sm->transition[i].name, ((f32)shared.transition_hit[i] /transition_total) *100);
                if (shared.pre_cond_failed[i])
                    printf(" pre-condition's failed: %u", shared.pre_cond_failed[i]);
                printf("\n");

            }
        }
    }

    PBT_FREE_MEMORY(counts_buffer, sizeof(u64) *sm->transition_count *2);
    PBT_FREE_MEMORY(checker_shared.tests, sizeof(Check_Test) *test_count);

    if (test->fp)
        fprintf(test->fp, "==========================================================\n\n");
    printf("==========================================================\n\n");

    pbti_sm_test_destroy(test, generator, NULL, false);
}

void pbt_add_thread_info(PBT_Test* test, const u8 start, const u8 max)
{
    if (test->type != PBT_Testing_State_Machine)
    {
        printf(PBT_RED "[PBT_ERROR] adding thread information needs to be in state_machine testing mode\n" PBT_RESET);
        return;
    }

    PBT_State_Machine* sm = test->state_machine;
    if (start < 2 || start > MAX_THREADS)
    {
        printf(PBT_YELLOW "[PBT_WARNING] multi-thread start threads request (%hhu) %s\n\tDefaulting to 2\n" PBT_RESET, start, start < 2 ? "< 2" : "> Max");
        sm->starting_thread = 2;
    }
    else
        sm->starting_thread = start;

    if (max == 0)
        sm->max_thread = MAX_THREADS;
    else if (max < sm->starting_thread || max > MAX_THREADS)
    {
        printf(PBT_YELLOW "[PBT_WARNING] multi-thread max threads request (%hhu) %s\n\tDefaulting to %d\n" PBT_RESET, max, max > MAX_THREADS ? "> Max" : "< start request", MAX_THREADS);
        sm->max_thread = MAX_THREADS;
    }
    else
        sm->max_thread = max;

    assert(sm->starting_thread >= 2 && sm->starting_thread <= MAX_THREADS);
    assert(sm->max_thread >= sm->starting_thread && sm->max_thread <= MAX_THREADS);
}

void pbt_add_goal(PBT_Test* test, void* goal_func)
{
    if (test->type != PBT_Testing_State_Machine)
    {
        printf(PBT_RED "[PBT_ERROR] adding goal requires state_machine testing mode\n" PBT_RESET);
        return;
    }

    PBT_State_Machine* sm = test->state_machine;

    sm->goal = (SUT_Goal)goal_func;
}


/* saved the rng calls into a collection to be shunk.
   setup = true will capture the setup
   setup = false will capture the rest of the sequence */
static void pbti_sm_collect_sequence(PBT_Collection** collection, PBT_Test* test, PBT_State_Machine* sm, Sequence* sequence, b8 setup)
{
    PBT_Generator** generator = sm->gen;
    if (setup)
    {
        for (u32 i = 0; i < sm->setup_rng_count; ++i)
        {
            u32 index = 0;
            pbti_build_collection_r(collection, test->gen_Tag[i].gen_info, &index,
                                    generator[i]->gen_Buffer + (generator[i]->elem_size *sequence->check_number), 0);
        }
    }
    else
    {
        for (u32 i = 0; i < sequence->count; ++i)
        {
            Step* s = &sequence->step[i];
            const PBT_State_Function* f = &sm->transition[s->function_idx];

            u32 rng_saved = 0;
            u32 rng_idx   = f->rng_start_index;
            while (rng_idx < f->rng_start_index + f->rng_count)
            {
                u32 index = 0;
                pbti_build_collection_r(collection, test->gen_Tag[rng_idx].gen_info, &index,
                                        generator[rng_idx]->gen_Buffer +(generator[rng_idx]->elem_size *s->rng_idx[rng_saved++]), 0);
                rng_idx++;
            }
        }
    }
}

static u32 pbti_next_transition(PBT_Test* test, PBT_State_Machine* sm, const u8 testing_state)
{
    // function generating state-transition
    if (sm->gen_func)
    {
        State_Transition_Gen state_gen;
        state_gen.count = 0;

        sm->gen_func(test, &sm->m_test, &state_gen, testing_state);

        if (state_gen.count == 1)
            return state_gen.state[0];
        else if (state_gen.count > 1)
        {
            assert(state_gen.count > 1);
            if (state_gen.state_weighting[0] > 0)
            {

                u32 percentage_blocks = 0;
                u32 function_map[state_gen.count];
                for (u32 i = 0; i < state_gen.count; ++i)
                {
                    percentage_blocks += state_gen.state_weighting[i];
                    function_map[i]    = percentage_blocks;
                }

                const u32 roll = pbt_random_u(0, percentage_blocks, &test->rng);
                u32 choice = 0;
                while (roll > function_map[choice])
                    choice++;

                assert(choice < state_gen.count);
                return state_gen.state[choice];
            }
            else
                return state_gen.state[pbt_random_u(0, state_gen.count -1, &test->rng)];
        }
    }

    // perctage driven choice
    if (sm->function_map && sm->function_map[0] > 0)
    {
        u32 roll = pbt_random_u(0, sm->percentage_blocks, &test->rng);
        u32 choice = 0;
        while (roll > sm->function_map[choice])
            choice++;
        return choice;
    }

    // random fallback
    return pbt_random_u(0, sm->transition_count -1, &test->rng);
}

static inline void pbti_sm_between(PBT_State_Machine* sm, const SM_Mode mode)
{
    if (sm->sym_ref_hashMap)
    {
        pbti_hashMap_destroy(sm->sym_ref_hashMap);
        sm->sym_ref_hashMap = NULL;
    }
    sm->between(&sm->m_test, mode);
}

// advancing the rng index's used in the state-transition


static inline void pbti_sm_advance_index(const PBT_State_Machine* sm, const PBT_State_Function* transition, PBT_Generator** generator, PBT_Tag_Value* tag_value, u16* gen_index)
{
    u32 i = transition->rng_start_index;
    while (i < transition->rng_count + transition->rng_start_index)
    {
        if (++gen_index[i -sm->setup_rng_count] == STATE_MACHINE_GEN_COUNT)
            gen_index[i -sm->setup_rng_count] = 0;
        tag_value[i].misc = generator[i]->gen_Buffer +((u64)generator[i]->elem_size *gen_index[i -sm->setup_rng_count]);
        i++;
    }
}

// re-sync rng tag pointers with gen_index
static inline void pbti_sm_resync_rng(PBT_Test* test, PBT_State_Machine* sm, PBT_Generator** generator, PBT_Tag_Value* tag_value, u16* gen_index)
{
    for (u32 i = sm->setup_rng_count; i < test->tag_count; ++i)
        tag_value[i].misc = generator[i]->gen_Buffer +(generator[i]->elem_size *gen_index[i -sm->setup_rng_count]);
}

#define PBT_PRINT_WIDTH 58
static inline void pbti_arg_print(const u32 func_len, const u32 arg_len, char* buffer)
{
    putchar('(');
    const i32 puffer = func_len +1;
    const i32 width  = PBT_PRINT_WIDTH -puffer;

    u32 printed = 0;
    i32 p = width;
    if (p + printed > arg_len)
    {
        printf("%s", buffer +printed);
        goto label_end;
    }
    else
    {
        while (p > 0 && buffer[printed +p] != ' ')
            p--;
        if (p == 0)
            p = width; // no space found to wrap at, hard-cut at width instead

        printf("%*s", p, buffer +printed);
        printed += p;
    }

    while (printed < arg_len)
    {
        p = width;
        if (p + printed > arg_len)
        {
            printf("%*s%s", puffer, "", buffer +printed);
            break;
        }

        while (p > 0 && buffer[printed +p] != ' ')
            p--;
        if (p == 0)
            p = width; // no space found to wrap at, hard-cut at width instead

        printf("%*s%*s", puffer, "", p, buffer +printed);
        printed += p;

    }
label_end:
    putchar(')');
}

/* rerolls one slot of RNG from a generator
   if function is NULL then setup will be used
   - then gen_index will point to the u32 check amount */
static void pbti_sm_rng_reroll(PBT_Test* test, PBT_Generator** generator, u16* gen_index, PBT_State_Function* function)
{
    if (function == NULL)
    {
        // setup
        u32 check_count = *(u32*)gen_index;
        for (u32 i = 0; i < test->state_machine->setup_rng_count; ++i)
        {
            u32 index = 0;
            pbti_gen_member_r(generator[i], test, test->gen_Tag[i].gen_info, &index, generator[i]->gen_Buffer + (generator[i]->elem_size *check_count), 0, 100.0);
        }

    }
    else
    {
        for (u32 i = function->rng_start_index; i < function->rng_count + function->rng_start_index; i++)
        {
            u32 index = 0;
            pbti_gen_member_r(generator[i], test, test->gen_Tag[i].gen_info, &index, generator[i]->gen_Buffer + (generator[i]->elem_size *gen_index[i -test->state_machine->setup_rng_count]), 0, 100.0);
        }
    }
}

/* assigns the rng values in the check_count for the setup
   to a sequence */
static inline void pbti_sm_assign_setup(const PBT_State_Machine* sm, const Sequence* sequence, PBT_Generator** generator, PBT_Tag_Value* tag_value)
{
    const u32 check_count = sequence->check_number;
    for (u32 i = 0; i < sm->setup_rng_count; ++i)
        tag_value[i].misc = generator[i]->gen_Buffer + ((u64)generator[i]->elem_size *check_count);
}

/* assigns the rng values in the index's
   to the tag_value's for state-transition functions
   - base is the index index's[] is relative to:
     f->rng_start_index when index's is a step's own compact rng_idx array,
     sm->setup_rng_count when index's is the shared sm->gen_index array */
static inline void pbti_sm_assign_rng(const PBT_State_Function* f, const u32 base, const u16* indexes, PBT_Generator** generator, PBT_Tag_Value* tag_value)
{
    for (u32 i = f->rng_start_index; i < f->rng_start_index +f->rng_count; ++i)
        tag_value[i].misc = generator[i]->gen_Buffer + ((u64)generator[i]->elem_size *indexes[i -base]);
}


static inline void pbti_sm_save_and_advance(PBT_State_Machine* sm, Sequence* sequence, PBT_Generator** generator, u16* gen_index, PBT_Tag_Value* tag_value, const u32 function_idx, Step* s)
{
    if (s == NULL)
        s = &sequence->step[sequence->count++];

    const PBT_State_Function* f = &sm->transition[function_idx];

    s->function_idx = function_idx;
    s->rng_count    = f->rng_count;
    s->rng_idx      = (u16*)pbti_arena_request(&sequence->arena, sizeof(u16) *s->rng_count);

    u32 r_idx = 0;
    for (u32 i = f->rng_start_index; i < f->rng_count + f->rng_start_index; i++)
    {
        s->rng_idx[r_idx++] = gen_index[i -sm->setup_rng_count];
        if (++gen_index[i -sm->setup_rng_count] == generator[i]->count) // loop back to the start of the buffer
            gen_index[i -sm->setup_rng_count] = 0;

        tag_value[i].misc = generator[i]->gen_Buffer +((u64)generator[i]->elem_size *gen_index[i -sm->setup_rng_count]);
    }
}

static void pbti_sm_print_setup(PBT_Test* test, PBT_State_Machine* sm, PBT_Tag_Value* tag_value)
{
    char args_str[MAX_ARG_STR];
    u32 arg_str_len = 0;
    args_str[0]     = '\0';


    printf("%s", sm->setup_name);
    for (u32 i = 0; i < sm->setup_rng_count; ++i)
    {
        pbt_generator_get_value(test->gen_Tag[i].gen_info, (u8*)tag_value[i].misc, &arg_str_len, args_str);
        arg_str_len += snprintf(args_str +arg_str_len, MAX_ARG_STR, "%s", i +1 < sm->setup_rng_count ? ", " : "");
    }
    pbti_arg_print(strlen(sm->setup_name), arg_str_len, args_str);
    putchar('\n');
}

static void pbti_sm_print_state_transition(PBT_Test* test, PBT_State_Machine* sm, PBT_State_Function* func, PBT_Tag_Value* tag_value)
{
    char args_str[MAX_ARG_STR];
    u32 arg_str_len = 0;
    args_str[0]     = '\0';

    printf("%s", func->name);

    for (u32 i = func->rng_start_index; i < func->rng_start_index + func->rng_count; ++i)
    {
        pbt_generator_get_value(test->gen_Tag[i].gen_info, (u8*)tag_value[i].misc, &arg_str_len, args_str);
        arg_str_len += snprintf(args_str +arg_str_len, MAX_ARG_STR, "%s", i +1 < func->rng_start_index + func->rng_count ? ", " : "");
    }
    pbti_arg_print(strlen(sm->setup_name), arg_str_len, args_str);
    putchar('\n');


}

#define State_Space_Search (flags & PBT_STATE_SPACE_SEARCH)
#define Keep_Trying        (flags & PBT_KEEP_TRYING)
/*
enum Sequence_Replay_Flags
{
    SEQUENCE_CHANGEABLE = (1<<0),  allows for the reply to change the sequence if
                                  Ret_Pre_Cond_Failed || Ret_Rng_Reroll are hit.
                                  Note: does not reroll the rng, as this would
                                        potential mess up late step calls
                                        just explores other transition and rng/index
                                        combinations

    SEQUENCE_STEPS_CHECK = (1<<1), checks the steps_on* to a buffer of bool's to allow
                                   allow for turn off individual steps


    SEQUECNE_PRETTY_PRINT = (1<<7)
};
enum Sequence_Replay_Return : u8
{
    Sequence_Passed,
    Sequence_Failed,
    Sequence_Invalid,
};

replays a sequence
    specific flags allow for different options in the replay

   Sequence_Replay_Return give back what happened during the reply
   */
static u8 pbti_sequence_replay(PBT_Test* test, PBT_State_Machine* sm, Sequence* sequence, const u8 flags, b8* steps_on)
{
    // local helper ptrs
    PBT_Generator** gen      = sm->gen;
    PBT_Tag_Value* tag_value = test->tag_value;
    const SM_State state     = flags & SEQUECNE_PRETTY_PRINT
                               ? Final_Printout_Run
                               : Sequence_Testing;

    SM_Return sm_ret = Ret_Passed;

    // reply set up
    if (!(sm->sm_flags & PBT_ONE_TIME_SETUP))
    {
        pbti_sm_assign_setup(sm, sequence, gen, tag_value);
        if (state == Final_Printout_Run)
            pbti_sm_print_setup(test, sm, tag_value);

        sm->setup(test, &sm->m_test, &sm_ret, state, Single_Thread);

        if (state == Final_Printout_Run && test->print)
        {
            test->print(test, &sm->m_test, NULL);
            putchar('\n');
        }

        if (sm_ret != Ret_Passed)
        {
            pbti_sm_between(sm, Single_Thread);
            return Sequence_Invalid;
        }
    }

    // reply sequence
    u32 i = 0;
    for ( ; i < sequence->count && sm_ret == Ret_Passed; ++i)
    {
        if (flags & SEQUENCE_STEPS_CHECK && !steps_on[i])
            continue;

        Step* s = &sequence->step[i];
        PBT_State_Function* func = &sm->transition[s->function_idx];

        // assign the rng index's
        if (s->rng_count > 0)
            pbti_sm_assign_rng(func, func->rng_start_index, s->rng_idx, gen, tag_value);

        if (state == Final_Printout_Run)
            pbti_sm_print_state_transition(test, sm, func, tag_value);

        func->transition(test, &sm->m_test, &sm_ret, state, Single_Thread, NULL);

        if (state == Final_Printout_Run && test->print)
        {
            test->print(test, &sm->m_test, NULL);
            putchar('\n');
        }

        if (state == Final_Printout_Run && !(sm_ret == Ret_Passed || sm_ret == Ret_Failed))
        {
            PBT_ERROR("step in final print run %s failed\n", sm_ret == Ret_Rng_Reroll ? "rng roll" : "pre condition");
            return Sequence_Invalid;
        }

        // if flag is set allow for the sequence to be changed
        if (flags & SEQUENCE_CHANGEABLE && (sm_ret == Ret_Pre_Cond_Failed || sm_ret == Ret_Rng_Reroll))
        {
            u32 tries = 0;
            u32 func_idx;
            do
            {
                if (tries++ == sm->transition_count)
                    break;

                sm_ret   = Ret_Passed;
                func_idx = pbti_next_transition(test, sm, Single_Thread);

                func = &sm->transition[func_idx];
                if (func->rng_count > 0)
                    pbti_sm_assign_rng(func, sm->setup_rng_count, sm->gen_index, gen, tag_value);

                func->transition(test, &sm->m_test, &sm_ret, Sequence_Testing, Single_Thread, NULL);

                if (sm_ret == Ret_Passed) // overwrite sequence with new transition
                    pbti_sm_save_and_advance(sm, sequence, gen, sm->gen_index, tag_value, func_idx, s);
            }
            while (!(sm_ret == Ret_Passed || sm_ret == Ret_Failed)); // also ends if new failure is found
        }
        else if (flags & TRY_TURNOFF_STEPS && (sm_ret == Ret_Pre_Cond_Failed || sm_ret == Ret_Rng_Reroll))
        {
            /* to allow the more steps to be turned off in reply is the pre-condition's fail
               only if its not the last step */
            steps_on[i] = false;
            sm_ret      = Ret_Passed;
        }
        else if (sm->sm_flags & PBT_STATE_SPACE_SEARCH)
        {
            /* for PBT_STATE_SPACE_SEARCH if the transition was successful, check the goal test.
               if that passes the test if successful so break and set Ret_Failed */
            switch (sm_ret)
            {
            case Ret_Passed:
            {
                if (sm->goal(sm->m_test.sut))
                    sm_ret = Ret_Failed;
            }
            break;

            case Ret_Failed:
            {
                return Sequence_Invalid; // make sure we check for failed POST_COND if given and set test as invalid
            }

            default:
                break;
            }
        }
    }

    pbti_sm_between(sm, Single_Thread);

    switch (sm_ret)
    {
    case Ret_Passed:
        assert(sequence->count == i);
        return Sequence_Passed;

    case Ret_Failed:
        sequence->count = i; // assign new length is sequence is shorter
        return Sequence_Failed;

    default:
        return Sequence_Invalid;
    }
}

static Sequence* pbti_sequence_cpy(Sequence* sequence)
{
    Sequence* cpy = (Sequence*)pbti_arena_with_struct_init(sizeof(Sequence) +
                    (sizeof(Step) *sequence->count), // allocate the memory for the steps
                    _1MiB);
    cpy->count = cpy->max = sequence->count;

    // copy over check number
    cpy->check_number = sequence->check_number;

    // copy each step
    for (u32 i = 0; i < sequence->count; ++i)
    {
        const Step* s = &sequence->step[i];
        Step* s_cpy   = &cpy->step[i];

        s_cpy->rng_count    = s->rng_count;
        s_cpy->function_idx = s->function_idx;
        s_cpy->rng_idx = (u16*)pbti_arena_request(&cpy->arena, sizeof(u16) *s_cpy->rng_count);

        memcpy(s_cpy->rng_idx, s->rng_idx, sizeof(u16) *s_cpy->rng_count);
    }

    return cpy;
}

static inline void pbti_sequence_destroy(Sequence* sequence)
{
    pbti_arena_with_struct_destroy(sequence, sizeof(Sequence) + (sizeof(Step) *sequence->max));
}

static inline void pbti_sm_sequence_reset(Sequence* sequence)
{
    sequence->count = 0;
    pbti_arena_reset(&sequence->arena);
}

enum PBT_ENUM_BASE(b8)
{
    COLLECT_STEPS = 0,
    COLLECT_SETUP = 1
};
static u64 pbti_sm_collection_shrinker(PBT_Test* test, PBT_State_Machine* sm, Sequence** sequence, const b8 setup)
{
    u64 count = 0;

    PBT_Collection* collection = pbt_collection_struct_init();
    pbti_sm_collect_sequence(&collection, test, sm, *sequence, setup);
    if (collection->elem_count > 0)
    {
        LOG("collection shrink on %s with %u elems", setup ? "setup" : "steps", collection->elem_count);
        test->test_flags |= PBT_LIB_SELF_CALL;

        count = pbt_shrinker_collection(collection, test);

        test->test_flags &= ~(PBT_LIB_SELF_CALL);

        *sequence = sm->sequence; // re-assigning local sequence ptr

        LOG(" %lu shrinks\n", count);
    }
    pbt_collection_free(collection);

    return count;
}

static u64 pbti_sm_binary_search_cut(PBT_Test* test, PBT_State_Machine* sm, Sequence** sequence)
{
    u64 shrinker_count = 0;
    Sequence* s        = *sequence;

    LOG("binary-search cut start len: %u ", s->count);

    u32 head = s->count >>1;
    u32 gap  = head;
    while (gap > 0 && s->count > 2)
    {
        u32 cpy_length = s->count -head;
        Sequence* cpy  = pbti_sequence_cpy(s);
        memmove(&cpy->step[0], &cpy->step[head], sizeof(Step)*(cpy_length));
        cpy->count = cpy_length;

        if (pbti_sequence_replay(test, sm, cpy, 0, NULL) == Sequence_Failed)
        {
            pbti_sequence_destroy(s);
            sm->sequence = s = cpy;
            shrinker_count++;
        }
        else
            pbti_sequence_destroy(cpy);

        gap >>= 1;
        head -= gap;
    }

    LOG("-> %u steps\n", s->count);

    *sequence = s;  // re-assigning local sequence ptr
    return shrinker_count;
}

static u64 pbti_sm_linear_cut(PBT_Test* test, PBT_State_Machine* sm, Sequence** sequence)
{
    u64 shrinker_count = 0;
    Sequence* s        = *sequence;
    LOG("linear single cut start len: %u ", s->count);

    // keeping track of the shortest failing sequence
    b8 shortest[s->count];
    memset(shortest, 1, sizeof(shortest));

    u8 shorter = false;
    b8 steps_on[s->count];
    memset(steps_on, 1, sizeof(steps_on));

    for (u32 i = 0; i < s->count; ++i)
    {
        if (!steps_on[i])
            continue;

        steps_on[i] = false; // turn the step off
        if (pbti_sequence_replay(test, sm, s, SEQUENCE_STEPS_CHECK | TRY_TURNOFF_STEPS, steps_on) != Sequence_Failed)
            memcpy(steps_on, shortest, sizeof(shortest)); // reset
        else
        {
            memcpy(shortest, steps_on, sizeof(shortest)); // save
            shorter = true;
        }
    }

    /* 3b: build new shorter sequence */
    if (shorter)
    {
        // working out how many steps we have removed
        u32 shorter_count = 0;
        for (u32 i = 0; i < s->count; ++i)
            if (!steps_on[i])
                shrinker_count++;

        const u32 len = s->count -shorter_count;
        Sequence* cpy = (Sequence*)pbti_arena_with_struct_init(sizeof(Sequence) +
                        (sizeof(Step) *len), // allocate the memory for the steps
                        _1MiB);
        cpy->max = len;

        // copy over check number
        cpy->check_number = s->check_number;

        // copy each step that is turned on
        for (u32 i = 0; i < s->count; ++i)
        {
            if (steps_on[i] == false)
                continue;

            assert(cpy->count < cpy->max);
            const Step* step = &s->step[i];
            Step* step_cpy   = &cpy->step[cpy->count++];

            step_cpy->rng_count    = step->rng_count;
            step_cpy->function_idx = step->function_idx;
            step_cpy->rng_idx = (u16*)pbti_arena_request(&cpy->arena, sizeof(u16) *step_cpy->rng_count);

            memcpy(step_cpy->rng_idx, step->rng_idx, sizeof(u16) *step_cpy->rng_count);
        }

        pbti_sequence_destroy(s);
        sm->sequence = s = cpy;
    }
    LOG("-> %u steps\n", s->count);

    *sequence = s;  // re-assigning local sequence ptr
    return shrinker_count;
}

static inline void pbti_sm_test_destroy(PBT_Test* test, PBT_Generator** generators, Sequence* s, b8 testing)
{
    if (s)
        pbti_sequence_destroy(s);

    if (testing)
    {
        PBT_State_Machine* sm = test->state_machine;

        pbti_sm_between(sm, Single_Thread);
        if (sm->after)
            sm->after(&sm->m_test, Single_Thread);
    }

    for (u32 i = 0; i < test->tag_count; ++i)
        pbti_destroy_gen(generators[i]);

    pbti_test_free(test);
}

#define STATE_MACHINE_SEQUENCE_SCALE 5
#define STATE_MACHINE_SEQUENCE_MIN   10
#define STATE_SPACE_SEARCH_LENGTH    STATE_MACHINE_GEN_COUNT
static inline b8 pbti_new_minimimum_found(PBT_Test* test, PBT_State_Machine* sm, Sequence** sequence, PBT_Generator** gen, Sequence** shortest, PBT_Generator** shortest_gen, const u32 test_count)
{
    Sequence* check   = *sequence;
    Sequence* minimal = *shortest;
    b8 found_min      = false;

    if (minimal == NULL || check->count < minimal->count)
    {
        found_min = true;
        if (minimal != NULL)
        {
            for (u32 i = 0; i < test->tag_count; ++i)
                pbti_destroy_gen(shortest_gen[i]);
            pbti_sequence_destroy(minimal);
        }

        *shortest = *sequence;
        memcpy((void*)shortest_gen, (void*)gen, sizeof(PBT_Generator*) *test->tag_count);
        for (u32 i = 0; i < test->tag_count; ++i)
        {
            gen[i] = sm->gen[i] = pbti_generator(test,
                                                 test->gen_Tag[i].gen_info,
                                                 i < sm->setup_rng_count
                                                 ? test_count
                                                 : sm->sm_flags & PBT_MULTI_THREAD_TEST ? MULTI_THREAD_GEN : STATE_MACHINE_GEN_COUNT);
        }

    }
    else
    {
        pbti_sequence_destroy(check);
        if (sm->sm_flags & PBT_STATE_SPACE_SEARCH)
            pbti_sm_regenerate_rng(test, gen);
    }

    sm->sequence = *sequence = (Sequence*)pbti_arena_with_struct_init(sizeof(Sequence)
                               + (sizeof(Step) *(sm->sm_flags & PBT_STATE_SPACE_SEARCH
                                       ? STATE_SPACE_SEARCH_LENGTH
                                       : (((test_count-1)/STATE_MACHINE_SEQUENCE_SCALE) +STATE_MACHINE_SEQUENCE_MIN))), // memory for the steps
                               _1MiB);

    return found_min;
}


static inline b8 pbti_state_machine_setup(PBT_Test* test, State_Gen gen_func, PBT_Print print, const u64 test_count, const u8 flags, const char* info)
{
    if (test == NULL || !(test->type == PBT_Testing_State_Machine))
    {
        PBT_ERROR("pbt test %s\n", test == NULL ? "is null" : "type is not State-Machine");
        return false;
    }

    if (test_count == 0)
    {
        PBT_ERROR("test_count == 0 in %s\n", info);
        return false;
    }

    PBT_State_Machine* state_machine = test->state_machine;
    if (state_machine->setup == NULL || state_machine->between == NULL || state_machine->transition_count == 0)
    {
        PBT_ERROR("%s\n", state_machine->setup == NULL ? "setup is null" : state_machine->between == NULL ? "between is null" : "no state transitions are defined");
        return false;
    }

    if (flags & PBT_STATE_SPACE_SEARCH && !test->state_machine->goal)
    {
        PBT_ERROR("State space flag set, but no goal test added\n");
        return false;
    }

    if (flags & PBT_STATE_SPACE_SEARCH)
        LOG("state-space search mode active\n");

    /* assigning info to test for use in later routines */
    test->print             = print;
    state_machine->sm_flags = flags;
    state_machine->gen_func = gen_func;

    /* initialise mini_arena
     * with exactly how much memory we will need */
    test->arena = pbti_arena_init((sizeof(u32)* state_machine->transition_count) // function_map
                                  + (sizeof(PBT_Generator*) * test->tag_count) // generator pointers
                                  + (sizeof(PBT_Tag_Value) * test->tag_count)  // Tag_Value's
                                  + (sizeof(u16) *(test->tag_count -state_machine->setup_rng_count))); // index buffer's



    /* function map is what allows the user to make percentage driven decisions
     * on what state-transition will be chosen next */
    state_machine->function_map = pbti_arena_request(test->arena, sizeof(u32) *state_machine->transition_count);

    for (u8 i = 0; i < state_machine->transition_count; ++i)
    {
        state_machine->percentage_blocks += state_machine->transition[i].percentage;
        state_machine->function_map[i]    = state_machine->percentage_blocks;
    }


    /* State-Machine RNG Generator's
        each RNG call gets it own generator and tag to be assigned before each call
        - Setup RNG, each gets a uniquely generated value
        - State-Transition's, get a buffer of STATE_MACHINE_GEN_COUNT for values,
          then as the state progresses the index's of the RNG values used are tracked
        - gen_index hold the current generator buffer index and will be advanced
          throughout the sequence.
          It is also saved in the Sequence step's to be used in the reply system
        - in State_Space_Search mode the generator will have the length of the
          sequence and will be regenerated after each run*/

    /* assign memory */
    test->tag_value          = pbti_arena_request(test->arena, sizeof(PBT_Tag_Value) *test->tag_count);
    state_machine->gen       = pbti_arena_request(test->arena, sizeof(PBT_Generator*) *test->tag_count);
    state_machine->gen_index = pbti_arena_request(test->arena, sizeof(u16) *(test->tag_count -state_machine->setup_rng_count));

    /* generate the RNG values */
    for (u32 i = 0; i < test->tag_count; ++i)
    {
        state_machine->gen[i] = pbti_generator(test,
                                               test->gen_Tag[i].gen_info,
                                               i < state_machine->setup_rng_count
                                               ? test_count
                                               : flags & PBT_MULTI_THREAD_TEST ? MULTI_THREAD_GEN : STATE_MACHINE_GEN_COUNT);

        test->tag_value[i].tag  = test->gen_Tag[i].tag;              // assigning the tag
        test->tag_value[i].misc = state_machine->gen[i]->gen_Buffer; // assigning the first value
    }

    return true;
}

void pbt_state_machine_run(PBT_Test* test, State_Gen gen_func, PBT_Print print, const u64 test_count, const u8 flags, const char* info)
{
    if (flags & PBT_MULTI_THREAD_TEST)
    {
        pbti_state_machine_run_multi(test, gen_func, print, test_count, flags, info);
        return;
    }

    LOG("pbt_state_machine_run called test: %s\n", info);

    /* testing parameter's and testing conditions are properly set
     * and assigning info to testing structs for use in later routines*/
    if (!pbti_state_machine_setup(test, gen_func, print, test_count, flags, info))
        return;

    LOG("testing set up properly\n");


    if (test->fp)
        fprintf(test->fp, "==========================================================\nState-Machine Test: %s\n\n", info);
    printf("==========================================================\ntest: %s\n\n", info);


    /* Local helper pointers */
    PBT_State_Machine* state_machine = test->state_machine;
    PBT_Generator** generator        = state_machine->gen;
    u16* gen_index                   = state_machine->gen_index;
    PBT_Tag_Value* tag_value         = test->tag_value;
    Sequence* shortest               = NULL;
    PBT_Generator* shortest_gen[test->tag_count];


    /* Calculating the max length of the testing sequence.
     * Given either test_count for normal mode, or set length if in state-space search */
    const u32 max_seq_len = State_Space_Search
                            ? STATE_SPACE_SEARCH_LENGTH
                            : (((test_count-1)/STATE_MACHINE_SEQUENCE_SCALE) +STATE_MACHINE_SEQUENCE_MIN);

    /* allocate memory for the sequence using the mini arena quick init */
    Sequence* sequence = (Sequence*)pbti_arena_with_struct_init(sizeof(Sequence)
                         + (sizeof(Step) *max_seq_len), // memory for the steps
                         _1MiB);
    sequence->max           = max_seq_len;
    state_machine->sequence = sequence; // assigning it to the state-machine struct


    /* setting up local information variables
     * sm_hit_count    = how many time a state transition was successfully executed in total
     * sm_hit          = counts the state transitions hit per sequence, then adds them to sm_hit_count if run is valid
     * pre_cond_failed = how many times a pre-condition was failed
     * failed_run      = how many times a run failed to be generated
     *                  (e.g. no valid next state-transition was found given a state)
     * total_transition_hit = total amount for state-transitions successfully executed
     * rng_reroll_count     = total amount of rng_rerolls
     * new_shortest_count   = for when the Keep_Trying flag is set, counts the number of new shortest sequences found
     * failure_found_count  = keeps track of how many times the failure/goal was hit
     * total_checks         = keep track how many checks in total for the Keep_Trying flag */

    u32 sm_hit_count[state_machine->transition_count];
    memset(sm_hit_count, 0, sizeof(sm_hit_count));
    u32 sm_hit[state_machine->transition_count];
    memset(sm_hit, 0, sizeof(sm_hit));
    u32 pre_cond_failed[state_machine->transition_count];
    memset(pre_cond_failed, 0, sizeof(pre_cond_failed));
    u32 failed_run_count     = 0;
    u32 total_transition_hit = 0;
    u32 rng_reroll_count     = 0;
    u32 new_shortest_count   = 0;
    u32 failure_found_count  = 0;
    u32 total_checks         = 0;


    /* testing control flow variables */
    u32 check = 0;
    SM_Return sm_ret = Ret_Passed;

    LOG("controls for test setup and ready to test\n");

keep_trying_label: // label for PBT_KEEP_TRYING flag
    while (check < test_count && sm_ret == Ret_Passed)
    {
        /* Generating a sequence */

        LOG("check %u, ", check +1);

        /* sequence control variables */
        b8 run_failed  = false;
        u32 rng_safety = 0;

        /* Step 1: Step up */
        sequence->check_number = check;
        if (!(flags & PBT_ONE_TIME_SETUP) || check == 0) // if the flag is set, set-up will only run once
        {
            if (state_machine->setup_rng_count > 0)  // assign if we have RNG calls in the setup
                pbti_sm_assign_setup(state_machine, sequence, generator, tag_value);

            state_machine->setup(test, &state_machine->m_test, &sm_ret, Sequence_Testing, Single_Thread);

            switch (sm_ret)
            {
            case Ret_Passed:
            {
                /* passed, setup is successful */
            }
            break;

            case Ret_Rng_Reroll:
            {
                if (++rng_safety == REROLL_LIMIT)
                {
                    PBT_ERROR("RNG reroll limit in setup hit\n");
                    pbti_sm_test_destroy(test, generator, sequence, false);
                    return;
                }
                pbti_sm_rng_reroll(test, generator, (u16*)&check, NULL);
                continue;
            }
            break;

            default:
            {
                PBT_ERROR("test failed to setup, ending testing\n");
                pbti_sm_test_destroy(test, generator, sequence, false);
            }
            return;
            }

            LOG("%s setup complete, ", flags & PBT_ONE_TIME_SETUP ? "one-time " : "");
        }

        /* sequence's start out small and slowly grow in length
           - unless in state-space search mode where we always just do the max */
        const u32 step_count = State_Space_Search
                               ? max_seq_len
                               : (check/STATE_MACHINE_SEQUENCE_SCALE) +STATE_MACHINE_SEQUENCE_MIN;


        /* sequence executing variables */
        u32 step = 0;
        u32 tries = 0;

        /* step 2: generate and test the sequence */
        while (step < step_count && sm_ret == Ret_Passed)
        {
            // 2a: choose next state-transition
            const u32 func_idx = pbti_next_transition(test, state_machine, Single_Thread);

            // 2b: test state-transition
            PBT_State_Function* func = &state_machine->transition[func_idx];
            func->transition(test, &state_machine->m_test, &sm_ret, Sequence_Testing, Single_Thread, NULL);


            // 2c: switch on return and do
            switch (sm_ret)
            {
            case Ret_Passed: // 2d: record valid step
            {
                sm_hit[func_idx]++;

                // saving the index's in step and advance to next
                pbti_sm_save_and_advance(state_machine, sequence, generator, gen_index, tag_value, func_idx, NULL);
                tries = 0;
                step++;

                /* for state-space search mode: check after each successful state-transition
                   the goal test. If true, we've found the state we are looking for and can
                   continue to shrinking */
                if (State_Space_Search && state_machine->goal(state_machine->m_test.sut))
                    sm_ret = Ret_Failed;
            }
            break;

            case Ret_Failed: // 2d: if failed end
            {
                if (State_Space_Search)
                {
                    step   = step_count; // end the search early if POST_COND has failed
                    sm_ret = Ret_Passed; // set sm_ret back to Ret_Passed for another sequence run
                }
                else
                    pbti_sm_save_and_advance(state_machine, sequence, generator, gen_index, tag_value, func_idx, NULL);  // still record the failing step itself
            }
            break;

            case Ret_Pre_Cond_Failed: // 2d: invalid step, re-choose transition
            {
                pre_cond_failed[func_idx]++; // record failure
                tries++;

                sm_ret = Ret_Passed;

                if (State_Space_Search)
                    pbti_sm_rng_reroll(test, generator, gen_index, func);
            }
            break;

            case Ret_Rng_Reroll: // 2d: invalid step, re-choose generate rng
            {
                if (++rng_safety == REROLL_LIMIT)
                {
                    printf("rng_safety: %u\n", rng_safety);
                    PBT_ERROR("RNG reroll limit state-transitions hit\n");
                    pbti_sm_test_destroy(test, generator, sequence, true);
                    return;
                }
                pbti_sm_rng_reroll(test, generator, gen_index, func);
                sm_ret = Ret_Passed;
            }
            break;

            default: // error
            {
                PBT_ERROR("Return value from state-transition unknown\n");
                pbti_sm_test_destroy(test, generator, sequence, true);
                return;
            }

            }

            // condition to fail sequence, plus 1 to allow for another chance of valid state-transitions
            if (tries == state_machine->transition_count +1)
            {
                if (check == 0 && flags & PBT_ONE_TIME_SETUP) // stops re-setup when flag is set and fails on check 0
                    check++;
                run_failed = true;
                break;
            }

        }

        /* step 3: call between to reset the SUT and model for the next round */
        pbti_sm_between(state_machine, Single_Thread);


        /* step 4: save sequence statistics and reset for next run if continuing */
        if (run_failed)
        {
            LOG("sequence failed, is being reset\n");
            failed_run_count++;

            pbti_sm_sequence_reset(sequence);

            if (State_Space_Search)
                pbti_sm_regenerate_rng(test, generator);
        }
        else if (sm_ret == Ret_Passed)
        {
            LOG("check %u passed with %u steps's\n", check, step_count);
            check++;

            // saving the transition's and asserting accuracy
            u32 count = 0;
            for (u32 i = 0; i < state_machine->transition_count; ++i)
            {
                sm_hit_count[i] += sm_hit[i];
                count += sm_hit_count[i];
            }
            total_transition_hit += step_count;
            rng_reroll_count     += rng_safety;

            pbti_sm_sequence_reset(sequence);
            assert(count == total_transition_hit); // make sure tally is correct

            if (State_Space_Search)
                pbti_sm_regenerate_rng(test, generator);
        }
        else
            assert(sm_ret == Ret_Failed); // test case for if-else condition

        memset(sm_hit, 0, sizeof(sm_hit));


        /* progress printout */
        if (Keep_Trying)
        {
            if (shortest)
                printf("\r\033[K\tminimum: %u, check: %u/%lu", shortest->count, check, test_count);
            else
                printf("\r\033[K\tno minimum found yet, check: %u/%lu", check, test_count);
        }
        else
            printf("\r\033[K\ttest %u %s with %u steps", check, State_Space_Search ? "failed to find goal state" : "passed", step_count);
        fflush(stdout);
    }
    printf("\r\033[K");

    if (sm_ret == Ret_Passed && shortest == NULL) // if shortest hasn't been set we have not found a failure case in the testing
    {
        if (State_Space_Search)
        {
            LOG("all %u checks failed to reach goal state\n", check);
            printf("\tall checks failed to reach goal state%s", failed_run_count || rng_reroll_count ? "\n\t" : "");
        }
        else // passed!! Info printout
        {
            LOG("all %u checks passed\n", check);
            printf("\tall checks passed%s", failed_run_count || rng_reroll_count ? "\n\t" : "");

        }
        if (failed_run_count)
            printf("discarded sequences %u", failed_run_count);
        if (rng_reroll_count)
            printf("%srng calls rerolled %u", failed_run_count ? ", " : "", rng_reroll_count);
        printf("\n\t(%u sequences, with %u state-transitions total)\n\tstate-transitions:\n", check, total_transition_hit);
        for (u8 i = 0; i < state_machine->transition_count; ++i)
        {
            printf("\t- %s (%0.2f%%)", state_machine->transition[i].name, ((f64)sm_hit_count[i] /total_transition_hit) *PERCENTAGE);
            if (pre_cond_failed[i])
                printf(" pre-condition's failed: %u", pre_cond_failed[i]);
            printf("\n");

        }
    }
    else // failed... :(
    {
        if (sm_ret == Ret_Passed) // fast path if the final run produced nothing to shrink
        {
            assert(Keep_Trying); // assert! Can only be in this state when the PBT_KEEP_TRYING flag is set
            goto print_out_label;
        }

        /* Shrinking sequence to minimum failure sequence

           Step 1: shrink set-up calls
           collects all of the rng calls in the set up
           trying to shrink them as much as will allow

           Step 2: binary-search sequence cut
           removing any big unnecessary steps at the start
           of the sequence to allow for the linear single cut to be quicker

           Step 3: linear singular sequence cut
           take turns at removing a single step and seeing if the sequence still fails
           - during the reply, and pre-condition's that fail will be turned off to see
           if there is a sequence that still failed user these conditions
           controlled with the flag TRY_TURN-OFF_STEPS

           Step 4: rerun the set-up with the reduced sequence
           found that this set is required to more likely get to the minimum
           failure sequence each time, as some setup parameters directly
           control how long the sequence is needed to find the failure.
           - this additional set help to find that reduced setup failure

           Step 5: collection shrinker on rng value in the state-transitions
           collection all the rng calls on the steps and tries to shrink them */

        u64 shrinker_count = 0;

        if ((state_machine->setup_rng_count > 0 && !(state_machine->sm_flags & PBT_ONE_TIME_SETUP)))
            shrinker_count += pbti_sm_collection_shrinker(test, state_machine, &sequence, COLLECT_SETUP);

        shrinker_count += pbti_sm_binary_search_cut(test, state_machine, &sequence);

        shrinker_count += pbti_sm_linear_cut(test, state_machine, &sequence);

        if ((state_machine->setup_rng_count > 0 && !(state_machine->sm_flags & PBT_ONE_TIME_SETUP)))
            shrinker_count += pbti_sm_collection_shrinker(test, state_machine, &sequence, COLLECT_SETUP);

        if (test->tag_count > state_machine->setup_rng_count)
            shrinker_count += pbti_sm_collection_shrinker(test, state_machine, &sequence, COLLECT_STEPS);



        /* PBT_KEEP_TRYING flag control component
         * Checks the newly shrunk minimum to see if it is shorter than the current shortest known sequence.
         * If it is then save the sequence, it's generators, and the statistics.
         * Then start checking from 0 checks, or if current check count if the sequence was not a new minimum.
         *
         * The routine ends when the total number of given checks have been executed, with no new minimum
         * discovered. */

        static u64 shrinker_minimum = 0; // static for reference to only the shortest failing case
        if (Keep_Trying)
        {
            failure_found_count++;
            if (pbti_new_minimimum_found(test, state_machine, &sequence, generator, &shortest, shortest_gen, test_count))
            {
                /* track statistics */
                shrinker_minimum = shrinker_count;
                new_shortest_count++;
                total_checks += check;

                check = 0; // reset check count on new minimum found
            }

            if (check < test_count)
            {
                pbti_sm_resync_rng(test, state_machine, generator, tag_value, gen_index); // re-syncs gen_indexes
                sm_ret = Ret_Passed; // set up the proper testing state

                goto keep_trying_label;
            }
        }



print_out_label:
        if (shortest)
        {
            assert(Keep_Trying);
            /* re-assign generators and sequence pointer to shortest found */
            pbti_sequence_destroy(sequence);
            sequence = shortest;

            for (u32 i = 0; i < test->tag_count; ++i)
            {
                pbti_destroy_gen(state_machine->gen[i]);
                state_machine->gen[i] = shortest_gen[i];
            }
        }

        /* print out statistic and shortest failure sequence */
        if (Keep_Trying)
        {
            printf("\tchecked %u times w/ %0.4f%% reaching %s state", total_checks +check, (f64)failure_found_count/(total_checks + check) *PERCENTAGE, State_Space_Search ? "goal" : "failure");
            if (failed_run_count)
                printf(", and %u discards", failed_run_count);
            putchar('\n');
            printf("\t%u new shortest sequences discovered\n", new_shortest_count);
            printf("\n\tshortest sequence found with %lu shrinks\n\n", shrinker_minimum);
        }
        else
        {
            LOG("check %u %s at step %u. Shrinking:\n", check, State_Space_Search ? "goal state" : "failure", sequence->count);
            printf("\t%s found after %u checks", State_Space_Search ? "goal state" : "failure", check);
            if (failed_run_count)
                printf(", and %u discards", failed_run_count);
            putchar('\n');
            printf("\n\tminimum sequence found after %lu shrinks\n\n", shrinker_count);
        }


        if (pbti_sequence_replay(test, state_machine, sequence, SEQUECNE_PRETTY_PRINT, NULL) != Sequence_Failed)
            printf("sequence no longer %s...\n", State_Space_Search ? "hits goal state" : "fails");
        else
        {
            if (State_Space_Search)
                printf("\n\tsetup + %u steps to goal state\n", sequence->count);
            else
                printf("\n\t%s\n", test->counter_example);
        }
    }
    /* if after state-transition is given */
    if (state_machine->after)
        state_machine->after(&state_machine->m_test, Single_Thread);

    if (test->fp)
        fprintf(test->fp, "==========================================================\n\n");
    printf("==========================================================\n\n");

    /* destroys all memory allocated for the test */
    pbti_sm_test_destroy(test, generator, sequence, false);

    LOG("memory destroyed for test %s, successfully exiting routine\n\n", info);
}

#endif
