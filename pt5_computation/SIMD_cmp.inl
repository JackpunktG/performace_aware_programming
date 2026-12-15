#ifndef SIMD_FLT_CMP
#define SIMD_FLT_CMP
#pragma once

#if defined(SIMD_UNORDERED) && defined(SIMD_SIGNALLING)
#define SIMD_EQ    24
#define SIMD_NEQ   20
#define SIMD_LT     9
#define SIMD_LE    10
#define SIMD_GE     5
#define SIMD_GT     6
#define SIMD_FALSE 19
#define SIMD_TRUE  31

#elif defined(SIMD_UNORDERED)
#define SIMD_EQ     8
#define SIMD_NEQ    4
#define SIMD_LT    25
#define SIMD_LE    26
#define SIMD_GE    21
#define SIMD_GT    22
#define SIMD_FALSE  3
#define SIMD_TRUE  15

#elif defined(SIMD_SIGNALLING)
#define SIMD_EQ    16
#define SIMD_NEQ   28
#define SIMD_LT     1
#define SIMD_LE     2
#define SIMD_GE    13
#define SIMD_GT    14
#define SIMD_FALSE 27
#define SIMD_TRUE  23

#else
#define SIMD_EQ     0
#define SIMD_NEQ   12
#define SIMD_LT    17
#define SIMD_LE    18
#define SIMD_GE    29
#define SIMD_GT    30
#define SIMD_FALSE 11
#define SIMD_TRUE   7
#endif

/* ref table
SIMD_CMP(==, Ordered, Quiet, 0, _CMP_EQ_OQ)
SIMD_CMP(==, Ordered, Signaling, 16, _CMP_EQ_OS)
SIMD_CMP(==, Unordered, Quiet, 8, _CMP_EQ_UQ)
SIMD_CMP(==, Unordered, Signaling, 24, _CMP_EQ_US)

SIMD_CMP(<, Ordered, Quiet, 17, _CMP_LT_OQ)
SIMD_CMP(<, Ordered, Signaling, 1, _CMP_LT_OS)
SIMD_CMP(<, Unordered, Quiet, 25, _CMP_NGE_UQ)
SIMD_CMP(<, Unordered, Signaling, 9, _CMP_NGE_US)

SIMD_CMP(<=, Ordered, Quiet, 18, _CMP_LE_OQ)
SIMD_CMP(<=, Ordered, Signaling, 2, _CMP_LE_OS)
SIMD_CMP(<=, Unordered, Quiet, 26, _CMP_NGT_UQ)
SIMD_CMP(<=, Unordered, Signaling, 10, _CMP_NGT_US)

SIMD_CMP(False, Ordered, Quiet, 11, _CMP_FALSE_OQ)
SIMD_CMP(False, Ordered, Signaling, 27, _CMP_FALSE_OS)
SIMD_CMP(False, Unordered, Quiet, 3, _CMP_UNORD_Q)
SIMD_CMP(False, Unordered, Signaling, 19, _CMP_UNORD_S)

SIMD_CMP(!=, Ordered, Quiet, 12, _CMP_NEQ_OQ)
SIMD_CMP(!=, Ordered, Signaling, 28, _CMP_NEQ_OS)
SIMD_CMP(!=, Unordered, Quiet, 4, _CMP_NEQ_UQ)
SIMD_CMP(!=, Unordered, Signaling, 20, _CMP_NEQ_US)

SIMD_CMP(>=, Ordered, Quiet, 29, _CMP_GE_OQ)
SIMD_CMP(>=, Ordered, Signaling, 13, _CMP_GE_OS)
SIMD_CMP(>=, Unordered, Quiet, 21, _CMP_NLT_UQ)
SIMD_CMP(>=, Unordered, Signaling, 5, _CMP_NLT_US)

SIMD_CMP(>, Ordered, Quiet, 30, _CMP_GT_OQ)
SIMD_CMP(>, Ordered, Signaling, 14, _CMP_GT_OS)
SIMD_CMP(>, Unordered, Quiet, 22, _CMP_NLE_UQ)
SIMD_CMP(>, Unordered, Signaling, 6, _CMP_NLE_US)

SIMD_CMP(True, Ordered, Quiet, 7, _CMP_ORD_Q)
SIMD_CMP(True, Ordered, Signaling, 23, _CMP_ORD_S)
SIMD_CMP(True, Unordered, Quiet, 15, _CMP_TRUE_UQ)
SIMD_CMP(True, Unordered, Signaling, 31, _CMP_TRUE_US)
*/
#endif
