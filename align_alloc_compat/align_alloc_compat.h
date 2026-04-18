/*
 * This header file relies on POSIX functions!
 * Before including this file, define _POSIX_C_SOURCE to the highest value you
 * require (at least 200809L). This header must be included before any other
 * files.
 */


/*
 * align_alloc_compat.h -- a header file that provides cross-platform
 *                         functions for aligned memory allocation and
 *                         deallocation.
 * version 0.9.0, Apr. 18, 2026
 *
 * License: zlib License
 *
 * Copyright (c) 2026 Kazushi Yamasaki
 *
 * This software is provided ‘as-is’, without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 * claim that you wrote the original software. If you use this software
 * in a product, an acknowledgment in the product documentation would be
 * appreciated but is not required.
 *
 * 2. Altered source versions must be plainly marked as such, and must not be
 * misrepresented as being the original software.
 *
 * 3. This notice may not be removed or altered from any source
 * distribution.
 */

#pragma once

#ifndef ALIGN_ALLOC_COMPAT_H
#define ALIGN_ALLOC_COMPAT_H


#if !defined(__cplusplus) && (!defined (__STDC_VERSION__) || (__STDC_VERSION__ < 199901L))
#error "This program requires C99 or higher."
#endif


#if defined(__cplusplus) && (__cplusplus < 201103L)
#error "This program requires C++11 or higher."
#endif


#include "align_alloc_compat_macros.h"
#include "cver_compat/cver_compat.h"


static inline size_t _cmpt_next_power_of_two(size_t n) {
	if (n == 0) return 1;
	if (n > (SIZE_MAX >> 1) + 1) return 0;

#if defined(_CMPT_HAVE_STDBIT_H)  // C23
	return stdc_bit_ceil(n);

#elif defined(_cmpt_gcc_clz_sizet)  // defined(__GNUC__)
	if (n == 1) return 1;

	size_t bits = sizeof(size_t) * CHAR_BIT;
	return (size_t)1 << (bits - _cmpt_gcc_clz_sizet(n - 1));

#elif defined(_CMPT_MSVC_BitScanReverse_sizet)  // defined(_MSC_VER)
	if (n == 1) return 1;

	unsigned long index;
	_CMPT_MSVC_BitScanReverse_sizet(&index, n - 1);
	return (size_t)1 << (index + 1);

#else
	n--;
	n |= n >> 1;
	n |= n >> 2;
	n |= n >> 4;
	n |= n >> 8;
	n |= n >> 16;
#if SIZE_MAX > UINT32_MAX
	n |= n >> 32;
#endif
	return n + 1;

#endif
}


// To meet alignment requirements, cmpt_align_alloc() might allocate more memory than the requested size.
static inline void* cmpt_align_alloc(size_t alignment, size_t size) {
	if ((size == 0) || (alignment == 0))
		return PTR_NULL;

	void* ptr = PTR_NULL;

#if _CMPT_ALIGN_ALLOC == ALIGN_STRATEGY_MSVC
	if (alignment < sizeof(void*))
		alignment = sizeof(void*);

	if ((alignment & (alignment - 1)) != 0) {
		alignment = _cmpt_next_power_of_two(alignment);
		if (alignment == 0) return PTR_NULL;
	}

	ptr = _aligned_malloc(size, alignment);

#elif _CMPT_ALIGN_ALLOC == ALIGN_STRATEGY_POSIX
	#ifndef PTR_SIZE_IS_POW2
		if (UNLIKELY((sizeof(void*) & (sizeof(void*) - 1)) != 0))
			return PTR_NULL;  // sizeof(void*) is not a power of two
	#endif

	if (alignment < sizeof(void*)) {
		alignment = sizeof(void*);
	} else {
		if (alignment > (SIZE_MAX - (sizeof(void*) - 1)))
			return PTR_NULL;

		alignment = (alignment + (sizeof(void*) - 1)) & ~(sizeof(void*) - 1);

		if ((alignment & (alignment - 1)) != 0) {
			alignment = _cmpt_next_power_of_two(alignment);
			if (alignment == 0) return PTR_NULL;
		}
	}

	if (posix_memalign(&ptr, alignment, size) != 0)
		ptr = PTR_NULL;

#elif _CMPT_ALIGN_ALLOC == ALIGN_STRATEGY_C11
	if ((alignment & (alignment - 1)) != 0) {
		alignment = _cmpt_next_power_of_two(alignment);
		if (alignment == 0) return PTR_NULL;
	}

	if (size > (SIZE_MAX - (alignment - 1)))
		return PTR_NULL;

	if (size < alignment)
		size = alignment;
	else
		size = (size + (alignment - 1)) & ~(alignment - 1);

	ptr = aligned_alloc(alignment, size);

#elif _CMPT_ALIGN_ALLOC == ALIGN_STRATEGY_C99
	#ifndef PTR_SIZE_IS_POW2
		if (UNLIKELY((sizeof(void*) & (sizeof(void*) - 1)) != 0))
			return PTR_NULL;  // sizeof(void*) is not a power of two
	#endif

	if (alignment < sizeof(void*)) {
		alignment = sizeof(void*);
	} else {
		if (alignment > (SIZE_MAX - (sizeof(void*) - 1)))
			return PTR_NULL;

		alignment = (alignment + (sizeof(void*) - 1)) & ~(sizeof(void*) - 1);

		if ((alignment & (alignment - 1)) != 0) {
			alignment = _cmpt_next_power_of_two(alignment);
			if (alignment == 0) return PTR_NULL;
		}
	}

	if (size > (SIZE_MAX - sizeof(void*) - (alignment - 1)))
		return PTR_NULL;

	// sizeof(void*) >= 1Byte
	void* raw = malloc((alignment - 1) + sizeof(void*) + size);
	if (raw == PTR_NULL) return PTR_NULL;

	uintptr_t addr = (uintptr_t)raw + sizeof(void*);
	uintptr_t aligned_addr = (addr + (alignment - 1)) & ~(uintptr_t)(alignment - 1);

	ptr = (void*)aligned_addr;
	((void**)ptr)[-1] = raw;
#endif

	return ptr;
}


static inline void cmpt_align_free(void* ptr) {
#if _CMPT_ALIGN_ALLOC == ALIGN_STRATEGY_MSVC
	_aligned_free(ptr);
#elif _CMPT_ALIGN_ALLOC == ALIGN_STRATEGY_C99
	if (ptr != PTR_NULL) free(((void**)ptr)[-1]);
#else
	free(ptr);
#endif
}


#endif  // !defined(ALIGN_ALLOC_COMPAT_H)
