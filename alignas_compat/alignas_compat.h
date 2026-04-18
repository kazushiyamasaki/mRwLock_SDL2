/*
 * alignas_compat.h -- a header file defining wrapper macros for alignas
 * version 0.9.0, Mar. 1, 2026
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

#ifndef ALIGNAS_COMPAT_H
#define ALIGNAS_COMPAT_H


#if defined(__GNUC__) && !defined(__clang__)
	#pragma GCC diagnostic push
	#pragma GCC diagnostic ignored "-Wunused-macros"
#endif


#if defined(__cplusplus) && (__cplusplus >= 201103L)
	#define ALIGNAS(n) alignas(n)
#elif defined(__GNUC__)
	#define ALIGNAS(n) __attribute__((aligned(n)))
#elif defined(_MSC_VER)
	#define ALIGNAS(n) __declspec(align(n))
#elif defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L)
	#define ALIGNAS(n) _Alignas(n)
#endif


#ifndef ALIGNAS
	#define NO_ALIGNAS
#endif


#if defined(__GNUC__) && !defined(__clang__)
	#pragma GCC diagnostic pop  /* -Wunused-macros */
#endif


#endif  /* ALIGNAS_COMPAT_H */
