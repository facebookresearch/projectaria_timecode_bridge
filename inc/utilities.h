/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the Apache 2.0 license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifndef SYSTEM_UTILITIES_H_
#define SYSTEM_UTILITIES_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define convert_to_ns(t) (U32T((t) * 12UL) + U32T((t) / 2UL))

#define MICROSECONDS_PER_SECOND     (1000000u)
#define NANOSECONDS_PER_MICROSECOND (1000u)
#define NANOSECONDS_PER_SECOND      (1000000000u)
#define NARROWING_CAST(T)           (T)
#define REINTERPRET_CAST(T)         (T)
#define CONST_CAST(T)               (T)

#define U8T(x)  ((uint8_t)(x))
#define U16T(x) ((uint16_t)(x))
#define U32T(x) ((uint32_t)(x))

#ifndef CASE_X_RETURN_STRING_X
#define CASE_X_RETURN_STRING_X(x) \
    case (x): {                   \
        return (#x);              \
    }
#endif

#if defined __GNUC__
#define UNUSED_ATTRIBUTE __attribute__((unused))
#else
#define UNUSED_ATTRIBUTE
#endif

int wait_ms(const int ms);

void print_ts_msg(const char *ident, const char *msg);

typedef union {
    uint32_t timestamp;
    uint8_t  ts_buffer[4];
} UTILITIES_TIMESTAMP_UNION;

/**
 * Given the argument uint16_t value, return the most significant byte.
 * @param[in]: uint16_t arg: the value for which the MSByte is desired.
 * @return: The most significant byte of the argument value.
 */
static inline uint8_t get_uint16_t_msbyte(const uint16_t arg)
{
    const uint16_t lsByteMask = ((uint16_t)0x00ffU);
    const uint8_t  result     = (uint8_t)((arg >> 8U) & lsByteMask);
    return result;
}    //

/**
 * Given the argument uint16_t value, return the least significant byte.
 * @param[in]: uint16_t arg: the value for which the LSByte is desired.
 * @return: The least significant byte of the argument value.
 */
static inline uint8_t get_uint16_t_lsbyte(const uint16_t arg)
{
    const uint16_t lsByteMask = ((uint16_t)0x00ffU);
    const uint8_t  result     = (uint8_t)(arg & lsByteMask);
    return result;
}    //

/**
 * Given the argument int16_t value, return the most significant byte.
 * @param[in]: int16_t arg: the value for which the MSByte is desired.
 * @return: The most significant byte of the argument value.
 */
static inline uint8_t get_int16_t_msbyte(const int16_t arg)
{
    const uint16_t u16_punned_arg = (uint16_t)arg;
    return get_uint16_t_msbyte(u16_punned_arg);
}    //

/**
 * Given the argument int16_t value, return the least significant byte.
 * @param[in]: int16_t arg: the value for which the LSByte is desired.
 * @return: The least significant byte of the argument value.
 */
static inline uint8_t get_int16_t_lsbyte(const int16_t arg)
{
    const uint16_t u16_punned_arg = (uint16_t)arg;
    return get_uint16_t_lsbyte(u16_punned_arg);
}    //

/*
 * Given the arguments, return the maximum value.
 *
 * @param[in]: value1: the first value parameter
 * @param[in]: value2: the second value parameter
 *
 * @return: the maximum value among {value1, value2}.
 */
static inline uint32_t max_uint32_t(const uint32_t value1, const uint32_t value2)
{
    const uint32_t result = (value1 >= value2) ? value1 : value2;
    return result;
}

/*
 * Given the arguments, return the minimum value.
 *
 * @param[in]: value1: the first value parameter
 * @param[in]: value2: the second value parameter
 *
 * @return: the minimum value among {value1, value2}.
 */
static inline uint32_t min_uint32_t(const uint32_t value1, const uint32_t value2)
{
    const uint32_t result = (value1 <= value2) ? value1 : value2;
    return result;
}

/*
 * Given the arguments, return the maximum value.
 *
 * @param[in]: value1: the first value parameter
 * @param[in]: value2: the second value parameter
 *
 * @return: the maximum value among {value1, value2}.
 */
static inline uint64_t max_uint64_t(const uint64_t value1, const uint64_t value2)
{
    const uint64_t result = (value1 >= value2) ? value1 : value2;
    return result;
}

/*
 * Given the arguments, return the minimum value.
 *
 * @param[in]: value1: the first value parameter
 * @param[in]: value2: the second value parameter
 *
 * @return: the minimum value among {value1, value2}.
 */
static inline uint64_t min_uint64_t(const uint32_t value1, const uint32_t value2)
{
    const uint64_t result = (value1 <= value2) ? value1 : value2;
    return result;
}

/**
 * Given the arguments (value), (lowerBound), (upperBound) return the original value iff
 * it lies between (lowerBound) and (upperBound) inclusively; otherwise return the closest
 * of { lowerBound, upperBound}.  q.v. std::clamp( v, low, high ).
 *
 * @paran[in]: value: the value which may be returned if it is between [lowerBound, upperBound].
 *
 * @param[in]: lowerBound: The value to be returned if (value) compares less than or equal to this
 * parameter.
 *
 * @param[in]: upperBound: The value to be returned if (value) compares greater than or equal to
 * this parameter.
 *
 * @return: value iff it lies in the range of [lowerBound, upperBound]; otherwise the closer
 * of { lowerBound, upperBound } to (value).
 */

static inline float clamp_float(const float value, const float lowerBound, const float upperBound)
{
    if (value < lowerBound) {
        return lowerBound;
    }
    if (value > upperBound) {
        return upperBound;
    }
    return value;
}

/**
 * Given the arguments (value), (lowerBound), (upperBound) return the original value iff
 * it lies between (lowerBound) and (upperBound) inclusively; otherwise return the closest
 * of { lowerBound, upperBound}.  q.v. std::clamp( v, low, high ).
 *
 * @paran[in]: value: the value which may be returned if it is between [lowerBound, upperBound].
 *
 * @param[in]: lowerBound: The value to be returned if (value) compares less than or equal to this
 * parameter.
 *
 * @param[in]: upperBound: The value to be returned if (value) compares greater than or equal to
 * this parameter.
 *
 * @return: value iff it lies in the range of [lowerBound, upperBound]; otherwise the closer
 * of { lowerBound, upperBound } to (value).
 */

static inline int32_t
clamp_int32_t(const int32_t value, const int32_t lowerBound, const int32_t upperBound)
{
    if (value < lowerBound) {
        return lowerBound;
    }
    if (value > upperBound) {
        return upperBound;
    }
    return value;
}

/**
 * Given the arguments (value), (lowerBound), (upperBound) return the original value iff
 * it lies between (lowerBound) and (upperBound) inclusively; otherwise return the closest
 * of { lowerBound, upperBound}.  q.v. std::clamp( v, low, high ).
 *
 * @paran[in]: value: the value which may be returned if it is between [lowerBound, upperBound].
 *
 * @param[in]: lowerBound: The value to be returned if (value) compares less than or equal to this
 * parameter.
 *
 * @param[in]: upperBound: The value to be returned if (value) compares greater than or equal to
 * this parameter.
 *
 * @return: value iff it lies in the range of [lowerBound, upperBound]; otherwise the closer
 * of { lowerBound, upperBound } to (value).
 */

static inline uint32_t
clamp_uint32_t(const uint32_t value, const uint32_t lowerBound, const uint32_t upperBound)
{
    if (value < lowerBound) {
        return lowerBound;
    }
    if (value > upperBound) {
        return upperBound;
    }
    return value;
}

/**
 * Given the argument,
 * return the most significant uint32_t of the argument's value encoding.
 *
 * @param[in]: argument: the operand.
 *
 * @return: the most significant uint32_t of the argument's value encoding.
 *
 */

static inline uint32_t get_high_uint32_t(const uint64_t arg)
{
    return ((uint32_t)(arg >> 32UL));
}

/**
 * Given the argument,
 * return the least significant uint32_t of the argument's value encoding.
 *
 * @param[in]: argument: the operand.
 *
 * @return: the least significant uint32_t of the argument's value encoding.
 *
 */

static inline uint32_t get_low_uint32_t(const uint64_t arg)
{
    return ((uint32_t)arg);
}

/**
 * Given the argument uint8_t value, return the most significant nibble.
 * @param[in]: uint8_t arg: the value for which the most significant nibble is desired.
 * @return: The most significant nibble of the argument value.
 */
static inline uint8_t get_uint8_t_msnibble(const uint8_t arg)
{
    const uint8_t result = (arg >> 4U);
    return result;
}    //

/**
 * Given the argument uint8_t value, return the least significant nibble.
 * @param[in]: uint8_t arg: the value for which the least significant nibble is desired.
 * @return: The least significant nibble of the argument value.
 */
static inline uint8_t get_uint8_t_lsnibble(const uint8_t arg)
{
    const uint8_t least_significant_nibble_bit_mask = 0x0fU;
    const uint8_t result                            = (arg & least_significant_nibble_bit_mask);
    return result;
}    //

/** An enumeration whose enumerands allow the designation of a count of bits from 00 to 32. */

enum E_BIT_COUNT {
    E_BIT_COUNT_00,
    E_BIT_COUNT_01,
    E_BIT_COUNT_02,
    E_BIT_COUNT_03,
    E_BIT_COUNT_04,
    E_BIT_COUNT_05,
    E_BIT_COUNT_06,
    E_BIT_COUNT_07,
    E_BIT_COUNT_08,
    E_BIT_COUNT_09,
    E_BIT_COUNT_10,
    E_BIT_COUNT_11,
    E_BIT_COUNT_12,
    E_BIT_COUNT_13,
    E_BIT_COUNT_14,
    E_BIT_COUNT_15,
    E_BIT_COUNT_16,
    E_BIT_COUNT_17,
    E_BIT_COUNT_18,
    E_BIT_COUNT_19,
    E_BIT_COUNT_20,
    E_BIT_COUNT_21,
    E_BIT_COUNT_22,
    E_BIT_COUNT_23,
    E_BIT_COUNT_24,
    E_BIT_COUNT_25,
    E_BIT_COUNT_26,
    E_BIT_COUNT_27,
    E_BIT_COUNT_28,
    E_BIT_COUNT_29,
    E_BIT_COUNT_30,
    E_BIT_COUNT_31,
    E_BIT_COUNT_32,
};

/** An enumeration whose enumerands allow the designation of a particular bit position from 00
 * to 32. */

enum E_BIT_NUMBER {
    E_BIT_NUMBER_00,
    E_BIT_NUMBER_01,
    E_BIT_NUMBER_02,
    E_BIT_NUMBER_03,
    E_BIT_NUMBER_04,
    E_BIT_NUMBER_05,
    E_BIT_NUMBER_06,
    E_BIT_NUMBER_07,
    E_BIT_NUMBER_08,
    E_BIT_NUMBER_09,
    E_BIT_NUMBER_10,
    E_BIT_NUMBER_11,
    E_BIT_NUMBER_12,
    E_BIT_NUMBER_13,
    E_BIT_NUMBER_14,
    E_BIT_NUMBER_15,
    E_BIT_NUMBER_16,
    E_BIT_NUMBER_17,
    E_BIT_NUMBER_18,
    E_BIT_NUMBER_19,
    E_BIT_NUMBER_20,
    E_BIT_NUMBER_21,
    E_BIT_NUMBER_22,
    E_BIT_NUMBER_23,
    E_BIT_NUMBER_24,
    E_BIT_NUMBER_25,
    E_BIT_NUMBER_26,
    E_BIT_NUMBER_27,
    E_BIT_NUMBER_28,
    E_BIT_NUMBER_29,
    E_BIT_NUMBER_30,
    E_BIT_NUMBER_31,
    E_BIT_NUMBER_32,
};

/**
 * Given the arguments, return a uint32_t containing a translated (shifted) bit field
 * derived from a given source argument's bit field of the same width.
 *
 * @param[in]: input_ls_bit_number: The E_BIT_NUMBER designating the input bit field's least
 * significant bit number.
 *
 * @param[in]: result_ls_bit_number: The E_BIT_NUMBER designating the result bit field's least
 * significant bit number.
 *
 * @param[in]: bit_field_width: The E_BIT_COUNT designating the input and result
 * bit fields' width in bits.
 *
 * @param[in] u32_input: The input datum containing the input bit field operand.
 *
 * @return: A uint32_t containing the result bit field of the given width and increasingly
 * occupying the bits starting at the given result_ls_bit_number.
 */

static inline uint32_t get_bit_field_translation(
    const enum E_BIT_NUMBER input_ls_bit_number,
    const enum E_BIT_NUMBER result_ls_bit_number,
    const enum E_BIT_COUNT  bit_field_width,
    const uint32_t          u32_input)
{
    const uint32_t bit_mask_for_bit_count = (uint32_t)(((0x01ULL) << (bit_field_width)) - 1ULL);

    const uint32_t input_field_value_right_aligned =
        ((u32_input >> ((uint8_t)input_ls_bit_number)) & bit_mask_for_bit_count);

    const uint32_t output_value = (input_field_value_right_aligned << result_ls_bit_number);

    return output_value;
}

/**
 * Given the argument uint32_t value, return byte #0 (the least significant byte).
 * @param[in]: uint32_t arg: the value for which byte #0 is desired.
 * @return: byte #0 of the argument value.
 */
static inline uint8_t get_uint32_t_byte_0(const uint32_t arg)
{
    const uint16_t lsByteMask = ((uint16_t)0x00ffU);
    const uint8_t  result     = (uint8_t)(arg & lsByteMask);
    return result;
}    //

/**
 * Given the argument uint32_t value, return byte #1 per. { (msb) 3, 2, 1, (lsb) 0 }.
 * @param[in]: uint32_t arg: the value for which byte #1 is desired.
 * @return: byte #1 of the argument value.
 */
static inline uint8_t get_uint32_t_byte_1(const uint32_t arg)
{
    const uint16_t lsByteMask = ((uint16_t)0x00ffU);
    const uint8_t  result     = (uint8_t)((arg >> 8) & lsByteMask);
    return result;
}    //

/**
 * Given the argument uint32_t value, return byte #2 per. { (msb) 3, 2, 1, (lsb) 0 }.
 * @param[in]: uint32_t arg: the value for which byte #2 is desired.
 * @return: byte #2 of the argument value.
 */
static inline uint8_t get_uint32_t_byte_2(const uint32_t arg)
{
    const uint16_t lsByteMask = ((uint16_t)0x00ffU);
    const uint8_t  result     = (uint8_t)((arg >> 16) & lsByteMask);
    return result;
}    //

/**
 * Given the argument uint32_t value, return byte #3 per. { (msb) 3, 2, 1, (lsb) 0 }.
 * @param[in]: uint32_t arg: the value for which byte #3 is desired.
 * @return: byte #3 of the argument value.
 */
static inline uint8_t get_uint32_t_byte_3(const uint32_t arg)
{
    const uint16_t lsByteMask = ((uint16_t)0x00ffU);
    const uint8_t  result     = (uint8_t)((arg >> 24) & lsByteMask);
    return result;
}    //

/**
 * Given the arguments, return the absolute value of the magnitude of the
 * difference between the arguments.
 *
 * @param[in]: argument_1
 * @param[in]: argument_2
 *
 * @return: return the absolute value of the magnitude of the
 * difference between the arguments.
 *
 */
static inline uint32_t get_uint32_t_abs_difference(
    const uint32_t argument_1,
    const uint32_t argument_2)
{
    const uint32_t result =
        ((argument_1 >= argument_2) ? (argument_1 - argument_2) : (argument_2 - argument_1));
    return result;
}

/** Given the argument pointer, return true if the argument value is the NULL pointer, otherwise
 * return false.
 *
 * @param[in]: p the argument pointer.
 * @return: return true if the argument value is the NULL pointer, otherwise return false.
 */

static inline bool is_null(const volatile void *const p)
{
    if (!p) {
        return true;
    }
    return false;
}

/** Given the argument value, return true if the value is even, otherwise return false.
 * @param[in]: value the argument value
 * @return: return true if the value is even, otherwise return false.
 */

static inline bool is_even(const uint32_t value)
{
    if (0 == (value % 2)) {
        return true;
    }
    return false;
}

struct S_uint16_t_array_3 {
    uint16_t array[3];
};
typedef struct S_uint16_t_array_3 T_S_uint16_t_array_3;

static inline T_S_uint16_t_array_3 sort_3_u16(uint16_t a, uint16_t b, uint16_t c)
{
    if (b < a) {
        const uint16_t original_a = a;
        a                         = b;
        b                         = original_a;
    }

    if (c < b) {
        const uint16_t original_b = b;
        b                         = c;
        c                         = original_b;
    }

    if (b < a) {
        const uint16_t original_a = a;
        a                         = b;
        b                         = original_a;
    }

    const T_S_uint16_t_array_3 result = {.array[0] = a, .array[1] = b, .array[2] = c};
    return result;
}

struct S_uint32_t_array_3 {
    uint32_t array[3];
};
typedef struct S_uint32_t_array_3 T_S_uint32_t_array_3;

static inline T_S_uint32_t_array_3 sort_3_u32(uint32_t a, uint32_t b, uint32_t c)
{
    if (b < a) {
        const uint32_t original_a = a;
        a                         = b;
        b                         = original_a;
    }

    if (c < b) {
        const uint32_t original_b = b;
        b                         = c;
        c                         = original_b;
    }

    if (b < a) {
        const uint32_t original_a = a;
        a                         = b;
        b                         = original_a;
    }

    const T_S_uint32_t_array_3 result = {.array[0] = a, .array[1] = b, .array[2] = c};
    return result;
}

static inline void default_initialize_UTILITIES_TIMESTAMP_UNION(
    volatile UTILITIES_TIMESTAMP_UNION *const p_s)
{
    if (is_null(p_s)) {
        return;
    }

    p_s->ts_buffer[0] = 0;
    p_s->ts_buffer[1] = 0;
    p_s->ts_buffer[2] = 0;
    p_s->ts_buffer[3] = 0;
    p_s->timestamp    = 0;
    return;
}

/**
 * Given the argument uint8_t MSB, and LSB values,
 * return the uint16_t composed of the argument
 * MSB and LSB values.
 *
 * @param[in]: uint8_t arg_msb: the most significant byte's value
 * @param[in]: uint8_t arg_lsb: the least significant byte's value
 *
 * @return: A uint16_t having the most significant byte and
 * least significant byte values from the arguments.
 */
static inline uint16_t get_uint16_t_from_uint8_t_pair(const uint8_t arg_msb, const uint8_t arg_lsb)
{
    const uint16_t u16_msb         = (uint16_t)arg_msb;
    const uint16_t u16_lsb         = (uint16_t)arg_lsb;
    const uint16_t u16_shifted_msb = (u16_msb << 8U);
    const uint16_t result          = (u16_shifted_msb | u16_lsb);
    return result;
}    //

/**
 * Given the four argument uint8_t values,
 * return the uint32_t composed of the argument byte values.
 *
 * @param[in]: uint8_t arg_byte_3: the most significant byte's value
 * @param[in]: uint8_t arg_byte_2: the second most significant byte's value
 * @param[in]: uint8_t arg_byte_1: the third significant byte's value
 * @param[in]: uint8_t arg_byte_0: the least significant byte's value
 *
 * @return: A uint32_t having the byte values from the arguments.
 */
static inline uint32_t get_uint32_t_from_uint8_t_quad(
    const uint8_t arg_byte_3,
    const uint8_t arg_byte_2,
    const uint8_t arg_byte_1,
    const uint8_t arg_byte_0)
{
    const uint32_t result =
        ((((uint32_t)arg_byte_3) << 24) | (((uint32_t)arg_byte_2) << 16) |
         (((uint32_t)arg_byte_1) << 8) | (((uint32_t)arg_byte_0)));
    return result;
}    //

static inline void delay_loop(const uint32_t delay_count)
{
    volatile uint32_t delay_counter;
    for (delay_counter = 0; delay_counter < delay_count; delay_counter += 1UL) {
        __asm(" nop;");
        __asm(" nop;");
        __asm(" nop;");
        __asm(" nop;");
        __asm(" nop;");
        __asm(" nop;");
        __asm(" nop;");
        __asm(" nop;");
        __asm(" nop;");
        __asm(" nop;");
    }
    return;
}

uint32_t sst_convert_to_frac_secs(uint64_t ns);

#endif /* SYSTEM_UTILITIES_H_ */
