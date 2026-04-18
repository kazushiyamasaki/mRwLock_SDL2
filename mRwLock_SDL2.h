/*
 * mRwLock_SDL2.h -- interface of a library that provides functions for
 *                   Read-Write Locks dependent on SDL2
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

#ifndef MRWLOCK_SDL2_H
#define MRWLOCK_SDL2_H


#include "mRwLock_SDL2_macros.h"


MRWLOCK_CPP_C_BEGIN


#include <stdbool.h>
#include <limits.h>

#include <SDL2/SDL.h>



// Macros to be defined before including the header

/*
 * Usage Options:
 * 1. Default:     If neither macro is defined, it functions as a traditional
 *                 linked library.
 * 2. Header-only: Define MRWLOCK_HEADER_ONLY to use it as a header-only
 *                 library.
 * 3. STB-style:   Define MRWLOCK_IMPLEMENTATION in exactly one source file to
 *                 include the implementation logic.
 */
#ifdef MRWLOCK_HEADER_ONLY
	#define MRWLOCK_API_SCS static inline
	#ifndef MRWLOCK_IMPLEMENTATION
		#define MRWLOCK_IMPLEMENTATION
	#endif
#else
	#define MRWLOCK_API_SCS
#endif


/*
 * Specify the CPU cache line size using MRWLOCK_CACHELINE_SIZE_BYTE.
 * It is highly recommended to use the value returned by
 * SDL_GetCPUCacheLineSize() for the specific environment where this will be
 * executed.
 */
#ifndef MRWLOCK_CACHELINE_SIZE_BYTE
	#define MRWLOCK_CACHELINE_SIZE_BYTE 64
#endif



// Constants used by mRwLock

/*
 * Return value for synchronization functions when a timeout occurs.
 * MRWLOCK_TIMEDOUT is set to the same value as SDL_MUTEX_TIMEDOUT.
 */
#define MRWLOCK_TIMEDOUT 1


/*
 * mRwLock_LogCategory is an enumeration of custom log categories defined
 * within the available range of SDL_LogCategory.
 * 12 slots are reserved from MRWLOCK_LOG_CATEGORY_START to
 * MRWLOCK_LOG_CATEGORY_END.
 */
#define MRWLOCK_LOG_CATEGORY_START INT_MAX - 1036
#define MRWLOCK_LOG_CATEGORY_END INT_MAX - 1025

typedef enum mRwLock_LogCategory {
	MRWLOCK_LOG_CATEGORY_ERROR = MRWLOCK_LOG_CATEGORY_START,
	MRWLOCK_LOG_CATEGORY_LIBRARY,
	MRWLOCK_LOG_CATEGORY_RESERVED1,
	MRWLOCK_LOG_CATEGORY_RESERVED2,
	MRWLOCK_LOG_CATEGORY_RESERVED3,
	MRWLOCK_LOG_CATEGORY_RESERVED4,
	MRWLOCK_LOG_CATEGORY_RESERVED5,
	MRWLOCK_LOG_CATEGORY_RESERVED6,
	MRWLOCK_LOG_CATEGORY_RESERVED7,
	MRWLOCK_LOG_CATEGORY_RESERVED8,
	MRWLOCK_LOG_CATEGORY_RESERVED9,
	MRWLOCK_LOG_CATEGORY_RESERVED10 = MRWLOCK_LOG_CATEGORY_END,
} mRwLock_LogCategory;



// Handle

/*
 * mRwLock
 * @brief: mRwLock* is used as a handle to a Read-Write Lock (RWLock).
 */
typedef struct mRwLock mRwLock;



// Create & Destroy

/*
 * mRwLock_Create
 * @brief: mRwLock_Create() allocates and initializes a new RWLock.
 * @details: A RWLock is a synchronization primitive that allows multiple
 *           threads to read a shared resource simultaneously while requiring
 *           exclusive access for write operations.
 * @return: The initialized and unlocked RWLock or NULL on failure; call
 *          SDL_GetError() for more information.
 */
MRWLOCK_API_SCS mRwLock* mRwLock_Create(void);

/*
 * mRwLock_Destroy
 * @brief: mRwLock_Destroy() deallocates or releases the resources associated
 *         with the specified RWLock.
 * @details: This function must be called when the lock is no longer needed to
 *           prevent memory leaks or resource exhaustion.
 * @param rwlock: The RWLock handle (mRwLock*) to be destroyed.
 * @return: true on success, false if it could not be destroyed (e.g., The lock
 *          is still in use).
 *          Call SDL_GetError() for more information on failure.
 */
MRWLOCK_API_SCS bool mRwLock_Destroy(mRwLock* rwlock);


// Lock for Reading

/*
 * mRwLock_LockForReading
 * @brief: mRwLock_LockForReading() acquires a shared read lock on the
 *         specified RWLock.
 * @details: This allows multiple threads to hold the lock simultaneously for
 *           reading, provided that no thread holds an exclusive write lock.
 *           If a thread already holds a write lock, or if other threads are
 *           waiting for write access, the calling thread will block until the
 *           lock becomes available for reading.
 * @param rwlock: The RWLock handle (mRwLock*) to be locked.
 * @return: true on success, false if it could not be locked (e.g., The same
 *          thread already holds a exclusive write lock).
 *          Call SDL_GetError() for more information on failure.
 * @note: Recursive locking, lock upgrading, and lock downgrading result in
 *        undefined behavior. Furthermore, a lock must be released by the same
 *        thread that acquired it; failure to do so also leads to undefined
 *        behavior.
 */
MRWLOCK_API_SCS bool mRwLock_LockForReading(mRwLock* rwlock);

/*
 * mRwLock_TryLockForReading
 * @brief: mRwLock_TryLockForReading() tries to acquire a shared read lock on
 *         the specified RWLock without blocking.
 * @details: This allows multiple threads to hold the lock simultaneously for
 *           reading, provided that no thread holds an exclusive write lock.
 *           If a thread already holds a write lock, or if other threads are
 *           waiting for write access, the calling thread will return
 *           immediately, indicating that the lock is currently unavailable for
 *           reading.
 * @param rwlock: The RWLock handle (mRwLock*) to try locking.
 * @return: 0 on success, `MRWLOCK_TIMEDOUT`, or -1 on failure (e.g., The same
 *          thread already holds a exclusive write lock).
 *          Call SDL_GetError() for more information on failure (returns -1).
 * @note: Recursive locking, lock upgrading, and lock downgrading result in
 *        undefined behavior. Furthermore, a lock must be released by the same
 *        thread that acquired it; failure to do so also leads to undefined
 *        behavior.
 */
MRWLOCK_API_SCS int mRwLock_TryLockForReading(mRwLock* rwlock);


// Lock for Writing

/*
 * mRwLock_LockForWriting
 * @brief: mRwLock_LockForWriting() acquires an exclusive write lock on the
 *         specified RWLock.
 * @details: This acquires an exclusive write lock on the resource, if no other
 *           threads hold the read or write locks.
 *           If any other threads currently hold a lock, the calling thread
 *           will block until all existing locks are released and the resource
 *           becomes available for exclusive access.
 * @param rwlock: The RWLock handle (mRwLock*) to be locked.
 * @return: true on success, false if it could not be locked (e.g., The same
 *          thread already holds a exclusive write lock).
 *          Call SDL_GetError() for more information on failure.
 * @note: Recursive locking, lock upgrading, and lock downgrading result in
 *        undefined behavior. Furthermore, a lock must be released by the same
 *        thread that acquired it; failure to do so also leads to undefined
 *        behavior.
 */
MRWLOCK_API_SCS bool mRwLock_LockForWriting(mRwLock* rwlock);

/*
 * mRwLock_TryLockForWriting
 * @brief: mRwLock_TryLockForWriting() tries to acquire an exclusive write lock
 *         on the specified RWLock without blocking.
 * @details: This acquires an exclusive write lock on the resource, if no other
 *           threads hold the read or write locks.
 *           If any other threads currently hold a lock, the calling thread
 *           will return immediately, indicating that the lock is currently
 *           unavailable for exclusive access.
 * @param rwlock: The RWLock handle (mRwLock*) to try locking.
 * @return: 0 on success, `MRWLOCK_TIMEDOUT`, or -1 on failure (e.g., The same
 *          thread already holds a exclusive write lock).
 *          Call SDL_GetError() for more information on failure (returns -1).
 * @note: Recursive locking, lock upgrading, and lock downgrading result in
 *        undefined behavior. Furthermore, a lock must be released by the same
 *        thread that acquired it; failure to do so also leads to undefined
 *        behavior.
 */
MRWLOCK_API_SCS int mRwLock_TryLockForWriting(mRwLock* rwlock);


// Unlock

/*
 * mRwLock_Unlock
 * @brief: mRwLock_Unlock() releases a lock previously held on the specified
 *         RWLock.
 * @details: This function is compatible with any lock type and automatically
 *           determines whether to release a shared read lock or an exclusive
 *           write lock based on the current state of the rwlock structure.
 * @return: true on success, false if it could not be unlocked (e.g., It was
 *          not locked with a shared read lock or an exclusive write lock).
 *          Call SDL_GetError() for more information on failure.
 * @note: A lock must be released by the same thread that acquired it; failure
 *        to do so also leads to undefined behavior.
 */
MRWLOCK_API_SCS bool mRwLock_Unlock(mRwLock* rwlock);

/*
 * Wrapper macros for mRwLock_Unlock(), named to maintain consistency with
 * their respective locking functions.
 */
#define mRwLock_UnlockForReading(rwlock) mRwLock_Unlock(rwlock)
#define mRwLock_UnlockForWriting(rwlock) mRwLock_Unlock(rwlock)



// Please do not edit the following code.

#ifdef MRWLOCK_IMPLEMENTATION
	#ifndef MRWLOCK_SDL2_C_INCLUDED
	#define MRWLOCK_SDL2_C_INCLUDED
		#include "mRwLock_SDL2.c"
	#endif  // !defined(MRWLOCK_SDL2_C_INCLUDED)
#endif  // defined(MRWLOCK_IMPLEMENTATION)


MRWLOCK_CPP_C_END


#endif  // !defined(MRWLOCK_SDL2_H)
