/*
 * align_alloc_compat_macros.h -- a header file defining macros used in
 *                                align_alloc_compat.h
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

#ifndef ALIGN_ALLOC_COMPAT_MACROS_H
#define ALIGN_ALLOC_COMPAT_MACROS_H


#ifndef LIKELY
	#ifdef __GNUC__
		#ifndef __clang__
			#pragma GCC diagnostic push
			#pragma GCC diagnostic ignored "-Wunused-macros"
		#endif

		#define LIKELY(x)   __builtin_expect(!!(x), 1)
		#define UNLIKELY(x) __builtin_expect(!!(x), 0)

		#ifndef __clang__
			#pragma GCC diagnostic pop  /* -Wunused-macros */
		#endif
	#else
		#define LIKELY(x)   (x)
		#define UNLIKELY(x) (x)
	#endif
#endif


#define ALIGN_STRATEGY_MSVC 1
#define ALIGN_STRATEGY_POSIX 2
#define ALIGN_STRATEGY_C11 3
#define ALIGN_STRATEGY_C99 4


#if defined(_MSC_VER) || defined(__MINGW32__)
	#include <malloc.h>
	#define _CMPT_ALIGN_ALLOC ALIGN_STRATEGY_MSVC
#elif defined (__unix__) || defined (__linux__) || defined (__APPLE__)
	#if !defined(_POSIX_C_SOURCE)
		#define _POSIX_C_SOURCE 200809L
	#elif (_POSIX_C_SOURCE < 200809L)
		#error "This program requires _POSIX_C_SOURCE >= 200809L"
	#endif
	#include <unistd.h>
	#if defined(_POSIX_ADVISORY_INFO) && (_POSIX_ADVISORY_INFO >= 200112L)
		#include <stdlib.h>
		#define _CMPT_ALIGN_ALLOC ALIGN_STRATEGY_POSIX
	#endif
#endif


#if !defined(_CMPT_ALIGN_ALLOC)
	#if (defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)) || (defined(__cplusplus) && (__cplusplus >= 201703L) && !defined(_MSC_VER))
		#include <stdlib.h>
		#define _CMPT_ALIGN_ALLOC ALIGN_STRATEGY_C11
	#else
		#include <stdlib.h>
		#define _CMPT_ALIGN_ALLOC ALIGN_STRATEGY_C99
	#endif
#endif


#include <stddef.h>
#include <stdint.h>


#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 202311L)
	#if defined(__has_include)
		#if __has_include(<stdbit.h>)
			#include <stdbit.h>
			#define _CMPT_HAVE_STDBIT_H
		#endif
	#endif
#endif


#ifdef __GNUC__
	#include <limits.h>
	#if (SIZE_MAX == ULLONG_MAX)
		#define _cmpt_gcc_clz_sizet(n) (size_t)__builtin_clzll((unsigned long long)(n))

	// Use #elif instead of #if because ULLONG_MAX might equal ULONG_MAX.
	#elif (SIZE_MAX == ULONG_MAX)
		#define _cmpt_gcc_clz_sizet(n) (size_t)__builtin_clzl((unsigned long)(n))

	#elif (SIZE_MAX == UINT_MAX)
		#define _cmpt_gcc_clz_sizet(n) (size_t)__builtin_clz((unsigned int)(n))
	#endif
#endif


#ifdef _MSC_VER
	#if (defined(_M_X64) || defined(_M_ARM64) || defined(_M_IX86) || defined(_M_ARM))
		#include <intrin.h>
	#endif

	#if (defined(_M_X64) || defined(_M_ARM64))
		#define _CMPT_MSVC_BitScanReverse_sizet(index, mask) _BitScanReverse64((index), (unsigned __int64)(mask))

	#elif (defined(_M_IX86) || defined(_M_ARM))
		#define _CMPT_MSVC_BitScanReverse_sizet(index, mask) _BitScanReverse((index), (unsigned long)(mask))
	#endif
#endif


#if defined(__x86_64__) || defined(__amd64__) || defined(_M_X64)
	#define _CMPT_ARCH_X86_64
#elif defined(__i386__) || defined(_M_IX86)
	#define _CMPT_ARCH_X86_32BIT
#elif defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64)
	#define _CMPT_ARCH_ARM64
#elif defined(__arm__) || defined(_M_ARM)
	#define _CMPT_ARCH_ARM32
#elif defined(__PPC64__) || defined(__ppc64__) || defined(_ARCH_PPC64) || defined(_M_PPC64) || defined(__powerpc64__)
	#define _CMPT_ARCH_PPC64
#elif defined(__PPC__) || defined(__ppc__) || defined(_ARCH_PPC) || defined(_M_PPC) || defined(__powerpc__)
	#define _CMPT_ARCH_PPC32
#elif defined(__riscv)
	#define _CMPT_ARCH_RISCV
#endif


#if defined(_CMPT_ARCH_X86_64) || defined(_CMPT_ARCH_X86_32BIT)	|| defined(_CMPT_ARCH_ARM64) || \
defined(_CMPT_ARCH_ARM32) || defined(_CMPT_ARCH_PPC64) || defined(_CMPT_ARCH_PPC32) || defined(_CMPT_ARCH_RISCV)
	#define PTR_SIZE_IS_POW2
#endif


#endif  // !defined(ALIGN_ALLOC_COMPAT_MACROS_H)
