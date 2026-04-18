/*
 * mRwLock_SDL2.c -- implementation part of a library that provides functions
 *                   for Read-Write Locks dependent on SDL2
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

#if defined (__unix__) || defined (__linux__) || defined (__APPLE__)
	#if !defined(_POSIX_C_SOURCE)
		#define _POSIX_C_SOURCE 200809L
	#elif (_POSIX_C_SOURCE < 200809L)
		#error "This program requires _POSIX_C_SOURCE >= 200809L"
	#endif
#endif
// This header must be included before any other files.
#include "align_alloc_compat/align_alloc_compat.h"


#include "mRwLock_SDL2.h"


#include "cver_compat/cver_compat.h"
#include "alignas_compat/alignas_compat.h"


#if !defined(__cplusplus) && (!defined (__STDC_VERSION__) || (__STDC_VERSION__ < 199901L))
#error "This program requires C99 or higher."
#endif


#if defined(__cplusplus) && (__cplusplus < 201103L)
#error "This program requires C++11 or higher."
#endif


#ifdef THREAD_LOCAL
	#define RECORD_WRITER_THREAD_ID(rwlock)	((rwlock)->writer_thread_id = &thread_id_anchor)
	#define ERASE_WRITER_THREAD_ID(rwlock)	((rwlock)->writer_thread_id = PTR_NULL)
	#define IS_WRITER_LOCK_OWNER(rwlock)	((rwlock)->writer_thread_id == &thread_id_anchor)
#endif


typedef unsigned char ubyte;


#ifdef THREAD_LOCAL
	static THREAD_LOCAL ubyte thread_id_anchor;
#endif


#ifdef NO_ALIGNAS
	#define ALIGNAS(n)
#endif


typedef struct ALIGNAS(MRWLOCK_CACHELINE_SIZE_BYTE) mRwLock {
#ifdef THREAD_LOCAL
	// 初期値 NULL: 実行中のWriterのスレッドにおける thread_id_anchor のポインタ
	ubyte* volatile writer_thread_id;
#endif
	SDL_sem* resource_sem;		// 初期値 1: リソースへの排他アクセス権
	SDL_sem* reader_gate_sem;	// 初期値 1: 新規Readerの進入ゲート
	SDL_atomic_t reader_cnt;	// 初期値 0: 現在のReader数
	SDL_atomic_t writer_cnt;	// 初期値 0: 待機中または実行中のWriter数
#ifndef MRWLOCK_OPTIMIZE_RESOURCE
	// キャッシュラインに合わせるためのパディング
	ubyte padding[
		MRWLOCK_CACHELINE_SIZE_BYTE - ((
			(sizeof(SDL_sem*) * 2) + (sizeof(SDL_atomic_t) * 2)
	#ifdef THREAD_LOCAL
			+ sizeof(ubyte*)
	#endif
		) % MRWLOCK_CACHELINE_SIZE_BYTE)
	];
#endif  // !defined(MRWLOCK_OPTIMIZE_RESOURCE)
} mRwLock;


MRWLOCK_API_SCS mRwLock* mRwLock_Create(void) {
	mRwLock* rwlock = (mRwLock*)cmpt_align_alloc(MRWLOCK_CACHELINE_SIZE_BYTE, sizeof(mRwLock));
	if (rwlock == PTR_NULL) {
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to allocate memory for mRwLock.");
		SDL_SetError("Failed to allocate memory for mRwLock.");

		return PTR_NULL;  // 失敗
	}

	rwlock->resource_sem = SDL_CreateSemaphore(1);
	if (rwlock->resource_sem == PTR_NULL) {
		const char* err = SDL_GetError();
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to create semaphore for mRwLock: %s", err);
		SDL_SetError("Failed to create semaphore for mRwLock: %s", err);

		cmpt_align_free(rwlock);
		return PTR_NULL;  // 失敗
	}

	rwlock->reader_gate_sem = SDL_CreateSemaphore(1);
	if (rwlock->reader_gate_sem == PTR_NULL) {
		const char* err = SDL_GetError();
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to create semaphore for mRwLock: %s", err);
		SDL_SetError("Failed to create semaphore for mRwLock: %s", err);

		SDL_DestroySemaphore(rwlock->resource_sem);
		cmpt_align_free(rwlock);
		return PTR_NULL;  // 失敗
	}

	rwlock->reader_cnt.value = 0;  // この時点では他者がアクセスすることはないのでアトミックでなくてよい
	rwlock->writer_cnt.value = 0;

#ifdef THREAD_LOCAL
	ERASE_WRITER_THREAD_ID(rwlock);
#endif

	return rwlock;  // 成功
}


MRWLOCK_API_SCS bool mRwLock_Destroy(mRwLock* rwlock) {
	if (rwlock == PTR_NULL) {
		SDL_LogInfo(MRWLOCK_LOG_CATEGORY_LIBRARY, "Not executed because the handle is NULL.");
		return true;
	}

	int reader_cnt = rwlock->reader_cnt.value;
	int writer_cnt = rwlock->writer_cnt.value;

#ifdef THREAD_LOCAL
	void* writer_thread_id = (void*)(rwlock->writer_thread_id);

	if (((reader_cnt > 0) && LIKELY(writer_thread_id == PTR_NULL)) ||
		(writer_cnt > 0) || (writer_thread_id != PTR_NULL)) {
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Attempted to destroy a locked mRwLock.\n    reader_cnt: %d\n    writer_cnt: %d\n    writer_thread_id: %p", reader_cnt, writer_cnt, writer_thread_id);
		SDL_SetError("Attempted to destroy a locked mRwLock.\n    reader_cnt: %d\n    writer_cnt: %d\n    writer_thread_id: %p", reader_cnt, writer_cnt, writer_thread_id);

#else
	if ((reader_cnt > 0) || (writer_cnt > 0)) {
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Attempted to destroy a locked mRwLock.\n    reader_cnt: %d\n    writer_cnt: %d", reader_cnt, writer_cnt);
		SDL_SetError("Attempted to destroy a locked mRwLock.\n    reader_cnt: %d\n    writer_cnt: %d", reader_cnt, writer_cnt);

#endif  // defined(THREAD_LOCAL) / !defined(THREAD_LOCAL)

		return false;  // 失敗
	}

	// 原因不明のReader内部破損を検出
	if (UNLIKELY(reader_cnt < 0))
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Reader count became negative. This indicates an internal error in mRwLock.");

	// 原因不明のWriter内部破損を検出
	else if (UNLIKELY(writer_cnt < 0))
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Writer count became negative. This indicates an internal error in mRwLock.");

#ifdef THREAD_LOCAL
	// 原因不明の内部破損を検出
	else if (UNLIKELY((reader_cnt > 0) && (writer_thread_id != PTR_NULL)))
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Reader count and writer thread ID both non-zero. This indicates an internal error in mRwLock.");
#endif

	SDL_DestroySemaphore(rwlock->resource_sem);
	SDL_DestroySemaphore(rwlock->reader_gate_sem);
	cmpt_align_free(rwlock);

	return true;  // 成功
}


MRWLOCK_API_SCS bool mRwLock_LockForReading(mRwLock* rwlock) {
	if (rwlock == PTR_NULL) {
		SDL_LogWarn(MRWLOCK_LOG_CATEGORY_ERROR, "Not executed because the handle is NULL.");
		SDL_SetError("Not executed because the handle is NULL.");

		return false;  // 失敗
	}

#ifdef THREAD_LOCAL
	if (IS_WRITER_LOCK_OWNER(rwlock)) {  // 既にこのスレッドがWriterとしてロックしている場合
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Deadlock detected: Reader lock requested while holding Writer lock.");
		SDL_SetError("Deadlock detected: Reader lock requested while holding Writer lock.");

		return false;  // 失敗
	}
#endif  // defined(THREAD_LOCAL)

	// Readerゲートを通過 (封鎖)
	if (UNLIKELY(SDL_SemWait(rwlock->reader_gate_sem) != 0)) {  // 失敗
		const char* err = SDL_GetError();
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to wait on reader_gate_sem: %s", err);
		SDL_SetError("Failed to wait on reader_gate_sem: %s", err);

		return false;  // 失敗
	}

	// Readerカウントをインクリメントし、インクリメント前のReader数を取得
	int prev_reader_cnt = SDL_AtomicIncRef(&(rwlock->reader_cnt));

	if (prev_reader_cnt == 0) {  // 自身が最初のReaderである場合
		// リソースセマフォを取得
		if (UNLIKELY(SDL_SemWait(rwlock->resource_sem) != 0)) {  // 失敗
			const char* err = SDL_GetError();
			SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to wait on resource_sem: %s", err);
			SDL_SetError("Failed to wait on resource_sem: %s", err);

			// Readerカウントをデクリメント
			SDL_AtomicDecRef(&(rwlock->reader_cnt));

			// Readerゲートを解放
			if (UNLIKELY(SDL_SemPost(rwlock->reader_gate_sem) != 0)) {  // 失敗
				const char* _err = SDL_GetError();
				SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to reader_gate_sem: %s", _err);
				SDL_SetError("Failed to wait on resource_sem: %s\nFailed to post to reader_gate_sem: %s", err, _err);
			}

			return false;  // 失敗
		}

	} else if (UNLIKELY(prev_reader_cnt < 0)) {  // 原因不明の内部破損を検出
		SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Reader count became negative. This indicates an internal error in mRwLock.");
		SDL_SetError("Reader count became negative. This indicates an internal error in mRwLock.");

		return false;  // 失敗
	}

	// Readerゲートを解放
	if (UNLIKELY(SDL_SemPost(rwlock->reader_gate_sem) != 0)) {  // 失敗
		const char* err = SDL_GetError();
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to reader_gate_sem: %s", err);
		SDL_SetError("Failed to post to reader_gate_sem: %s", err);

		return false;  // 失敗
	}

	return true;  // 成功
}


MRWLOCK_API_SCS int mRwLock_TryLockForReading(mRwLock* rwlock) {
	if (rwlock == PTR_NULL) {
		SDL_LogWarn(MRWLOCK_LOG_CATEGORY_ERROR, "Not executed because the handle is NULL.");
		SDL_SetError("Not executed because the handle is NULL.");

		return -1;  // 失敗
	}

#ifdef THREAD_LOCAL
	if (IS_WRITER_LOCK_OWNER(rwlock)) {  // 既にこのスレッドがWriterとしてロックしている場合
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Deadlock detected: Reader lock requested while holding Writer lock.");
		return SDL_SetError("Deadlock detected: Reader lock requested while holding Writer lock.");
	}
#endif  // defined(THREAD_LOCAL)

	// Readerゲートを通過 (封鎖)
	int ret_reader_gate_sem = SDL_SemTryWait(rwlock->reader_gate_sem);
	if (ret_reader_gate_sem == SDL_MUTEX_TIMEDOUT) {  // タイムアウト
		return MRWLOCK_TIMEDOUT;

	} else if (UNLIKELY(ret_reader_gate_sem < 0)) {  // 失敗
		const char* err = SDL_GetError();
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to wait on reader_gate_sem: %s", err);
		return SDL_SetError("Failed to wait on reader_gate_sem: %s", err);
	}

	// Readerカウントをインクリメントし、インクリメント前のReader数を取得
	int prev_reader_cnt = SDL_AtomicIncRef(&(rwlock->reader_cnt));

	if (prev_reader_cnt == 0) {  // 自身が最初のReaderである場合
		// リソースセマフォを取得
		int ret_resource_sem = SDL_SemTryWait(rwlock->resource_sem);
		if (ret_resource_sem != 0) {  // タイムアウト or 失敗
			const char* err = SDL_GetError();  // 失敗時の処理に必要、後でも使うのでこの時点で取得
			if (UNLIKELY(ret_resource_sem != SDL_MUTEX_TIMEDOUT)) {  // 失敗
				SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to wait on resource_sem: %s", err);
				SDL_SetError("Failed to wait on resource_sem: %s", err);
			} else {
				ret_resource_sem = MRWLOCK_TIMEDOUT;
			}

			// Readerカウントをデクリメント
			SDL_AtomicDecRef(&(rwlock->reader_cnt));

			// Readerゲートを解放
			if (UNLIKELY(SDL_SemPost(rwlock->reader_gate_sem) != 0)) {  // 失敗
				const char* _err = SDL_GetError();
				SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to reader_gate_sem: %s", _err);

				if (ret_resource_sem == MRWLOCK_TIMEDOUT)  // タイムアウト → 失敗
					return SDL_SetError("Failed to post to reader_gate_sem: %s", _err);
				else  // 失敗 → 失敗
					return SDL_SetError("Failed to wait on resource_sem: %s\nFailed to post to reader_gate_sem: %s", err, _err);
			}

			return ret_resource_sem;  // タイムアウト or 失敗
		}

	} else if (UNLIKELY(prev_reader_cnt < 0)) {  // 原因不明の内部破損を検出
		SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Reader count became negative. This indicates an internal error in mRwLock.");
		return SDL_SetError("Reader count became negative. This indicates an internal error in mRwLock.");
	}

	// Readerゲートを解放
	if (UNLIKELY(SDL_SemPost(rwlock->reader_gate_sem) != 0)) {  // 失敗
		const char* err = SDL_GetError();
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to reader_gate_sem: %s", err);
		return SDL_SetError("Failed to post to reader_gate_sem: %s", err);
	}

	return 0;  // 成功
}


MRWLOCK_API_SCS bool mRwLock_LockForWriting(mRwLock* rwlock) {
	if (rwlock == PTR_NULL) {
		SDL_LogWarn(MRWLOCK_LOG_CATEGORY_ERROR, "Not executed because the handle is NULL.");
		SDL_SetError("Not executed because the handle is NULL.");

		return false;  // 失敗
	}

#ifdef THREAD_LOCAL
	if (IS_WRITER_LOCK_OWNER(rwlock)) {  // 既にこのスレッドがWriterとしてロックしている場合
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Deadlock detected: Writer lock requested while holding Writer lock.");
		SDL_SetError("Deadlock detected: Writer lock requested while holding Writer lock.");

		return false;  // 失敗
	}
#endif  // defined(THREAD_LOCAL)

	// Writerカウントをインクリメントし、インクリメント前のWriter数を取得
	int prev_writer_cnt = SDL_AtomicIncRef(&(rwlock->writer_cnt));

	if (prev_writer_cnt == 0) {  // 自身が唯一待機中のWriterである場合
		// Readerゲートを封鎖
		if (UNLIKELY(SDL_SemWait(rwlock->reader_gate_sem) != 0)) {  // 失敗
			const char* err = SDL_GetError();
			SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to wait on reader_gate_sem: %s", err);
			SDL_SetError("Failed to wait on reader_gate_sem: %s", err);

			// Writerカウントをデクリメント
			SDL_AtomicDecRef(&(rwlock->writer_cnt));

			return false;  // 失敗
		}

	} else if (UNLIKELY(prev_writer_cnt < 0)) {  // 原因不明の内部破損を検出
		SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Writer count became negative. This indicates an internal error in mRwLock.");
		SDL_SetError("Writer count became negative. This indicates an internal error in mRwLock.");

		return false;  // 失敗
	}

	// リソースセマフォを取得
	if (UNLIKELY(SDL_SemWait(rwlock->resource_sem) != 0)) {  // 失敗
		const char* err = SDL_GetError();
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to wait on resource_sem: %s", err);
		SDL_SetError("Failed to wait on resource_sem: %s", err);

		// Writerカウントをデクリメント
		if (SDL_AtomicDecRef(&(rwlock->writer_cnt))) {  // 自身が唯一待機中のWriterである場合
			// Readerゲートを解放
			if (UNLIKELY(SDL_SemPost(rwlock->reader_gate_sem) != 0)) {  // 失敗
				const char* _err = SDL_GetError();
				SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to reader_gate_sem: %s", _err);
				SDL_SetError("Failed to wait on resource_sem: %s\nFailed to post to reader_gate_sem: %s", err, _err);
			}
		}

		return false;  // 失敗
	}

#ifdef THREAD_LOCAL
	// Writerのスレッドを記録
	RECORD_WRITER_THREAD_ID(rwlock);
#endif

	return true;  // 成功
}


MRWLOCK_API_SCS int mRwLock_TryLockForWriting(mRwLock* rwlock) {
	if (rwlock == PTR_NULL) {
		SDL_LogWarn(MRWLOCK_LOG_CATEGORY_ERROR, "Not executed because the handle is NULL.");
		SDL_SetError("Not executed because the handle is NULL.");

		return -1;  // 失敗
	}

#ifdef THREAD_LOCAL
	if (IS_WRITER_LOCK_OWNER(rwlock)) {  // 既にこのスレッドがWriterとしてロックしている場合
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Deadlock detected: Writer lock requested while holding Writer lock.");
		return SDL_SetError("Deadlock detected: Writer lock requested while holding Writer lock.");
	}
#endif  // defined(THREAD_LOCAL)

	// Writerカウントをインクリメントし、インクリメント前のWriter数を取得
	int prev_writer_cnt = SDL_AtomicIncRef(&(rwlock->writer_cnt));

	if (prev_writer_cnt == 0) {  // 自身が唯一待機中のWriterである場合
		// Readerゲートを封鎖
		int ret_reader_gate_sem = SDL_SemTryWait(rwlock->reader_gate_sem);
		if (ret_reader_gate_sem != 0) {  // タイムアウト or 失敗
			if (UNLIKELY(ret_reader_gate_sem != SDL_MUTEX_TIMEDOUT)) {  // 失敗
				const char* err = SDL_GetError();
				SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to wait on reader_gate_sem: %s", err);
				SDL_SetError("Failed to wait on reader_gate_sem: %s", err);
			} else {
				ret_reader_gate_sem = MRWLOCK_TIMEDOUT;
			}

			// Writerカウントをデクリメント
			SDL_AtomicDecRef(&(rwlock->writer_cnt));

			return ret_reader_gate_sem;  // タイムアウト or 失敗
		}

	} else if (UNLIKELY(prev_writer_cnt < 0)) {  // 原因不明の内部破損を検出
		SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "Writer count became negative. This indicates an internal error in mRwLock.");
		return SDL_SetError("Writer count became negative. This indicates an internal error in mRwLock.");
	}

	// リソースセマフォを取得
	int ret_resource_sem = SDL_SemTryWait(rwlock->resource_sem);
	if (ret_resource_sem != 0) {  // タイムアウト or 失敗
		const char* err = SDL_GetError();  // 失敗時の処理に必要、後でも使うのでこの時点で取得
		if (UNLIKELY(ret_resource_sem != SDL_MUTEX_TIMEDOUT)) {  // 失敗
			SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to wait on resource_sem: %s", err);
			SDL_SetError("Failed to wait on resource_sem: %s", err);
		} else {
			ret_resource_sem = MRWLOCK_TIMEDOUT;
		}

		// Writerカウントをデクリメント
		if (SDL_AtomicDecRef(&(rwlock->writer_cnt))) {  // 自身が唯一待機中のWriterである場合
			// Readerゲートを解放
			if (UNLIKELY(SDL_SemPost(rwlock->reader_gate_sem) != 0)) {  // 失敗
				const char* _err = SDL_GetError();
				SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to reader_gate_sem: %s", err);

				if (ret_resource_sem == MRWLOCK_TIMEDOUT)  // タイムアウト → 失敗
					return SDL_SetError("Failed to post to reader_gate_sem: %s", _err);
				else  // 失敗 → 失敗
					return SDL_SetError("Failed to wait on resource_sem: %s\nFailed to post to reader_gate_sem: %s", err, _err);
			}
		}

		return ret_resource_sem;  // タイムアウト or 失敗
	}

#ifdef THREAD_LOCAL
	// Writerのスレッドを記録
	RECORD_WRITER_THREAD_ID(rwlock);
#endif

	return 0;  // 成功
}


MRWLOCK_API_SCS bool mRwLock_Unlock(mRwLock* rwlock) {
	if (rwlock == PTR_NULL) {
		SDL_LogWarn(MRWLOCK_LOG_CATEGORY_ERROR, "Not executed because the handle is NULL.");
		SDL_SetError("Not executed because the handle is NULL.");

		return false;  // 失敗
	}

	// あくまで現状の値で条件分けするために取得している。必ずアンロック操作はアトミックな関数を用いること
	int reader_cnt = rwlock->reader_cnt.value;
	int writer_cnt = rwlock->writer_cnt.value;

#ifdef THREAD_LOCAL
	void* writer_thread_id = (void*)(rwlock->writer_thread_id);
#endif

#ifdef THREAD_LOCAL
	// Readerがロックしているはずなのに writer thread ID がある
	if (UNLIKELY((reader_cnt > 0) && (writer_thread_id != PTR_NULL))) {
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Reader count and writer thread ID both non-zero. This indicates an internal error in mRwLock.");
		SDL_SetError("Reader count and writer thread ID both non-zero. This indicates an internal error in mRwLock.");

	// Readerロックされている場合
	} else if (reader_cnt > 0) {
#else
	if (reader_cnt > 0) {
#endif
		// Readerカウントをデクリメント
		reader_cnt = SDL_AtomicAdd(&(rwlock->reader_cnt), - 1);

		if (reader_cnt == 1) {  // 自身が最後のReaderである場合
			// リソースセマフォを解放
			if (UNLIKELY(SDL_SemPost(rwlock->resource_sem) != 0)) {  // 失敗
				const char* err = SDL_GetError();
				SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to resource_sem: %s", err);
				SDL_SetError("Failed to post to resource_sem: %s", err);

				// Readerカウントを戻す (インクリメント)
				SDL_AtomicIncRef(&(rwlock->reader_cnt));
				return false;  // 失敗
			}

		// 呼び出し回数がReaderのロック回数より多かった場合
		} else if (UNLIKELY(reader_cnt <= 0)) {
			SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "mRwLock_Unlock() called too many times.");
			SDL_SetError("mRwLock_Unlock() called too many times.");

			return false;  // 失敗
		}

		return true;  // 成功

	// Writerロックされている場合
#ifdef THREAD_LOCAL
	} else if ((writer_cnt > 0) && IS_WRITER_LOCK_OWNER(rwlock)) {
#else
	} else if (writer_cnt > 0) {
#endif
		// Writerカウントをデクリメント
		writer_cnt = SDL_AtomicAdd(&(rwlock->writer_cnt), - 1);

		// Writerカウントが異常値をとっていた場合
		if (UNLIKELY(writer_cnt <= 0)) {
			SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Invalid attempt to release writer lock by multiple threads.");
			SDL_SetError("Invalid attempt to release writer lock by multiple threads.");

			return false;  // 失敗
		}

#ifdef THREAD_LOCAL
		// Writer thread ID を消去
		ERASE_WRITER_THREAD_ID(rwlock);
#endif

		// リソースセマフォを解放
		if (UNLIKELY(SDL_SemPost(rwlock->resource_sem) != 0)) {  // 失敗
			const char* err = SDL_GetError();
			SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to resource_sem: %s", err);
			SDL_SetError("Failed to post to resource_sem: %s", err);

			// Writerカウントを戻す (インクリメント)
			SDL_AtomicIncRef(&(rwlock->writer_cnt));
			return false;  // 失敗
		}

		if (SDL_AtomicGet(&(rwlock->writer_cnt)) == 0) {  // 自身が待機列で最後のWriterである場合
			// Readerゲートを解放
			if (UNLIKELY(SDL_SemPost(rwlock->reader_gate_sem) != 0)) {  // 失敗
				const char* err = SDL_GetError();
				SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Failed to post to reader_gate_sem: %s", err);
				SDL_SetError("Failed to wait on resource_sem: %s\nFailed to post to reader_gate_sem: %s", err);

				// Writerカウントを戻す (インクリメント)
				SDL_AtomicIncRef(&(rwlock->writer_cnt));
				return false;  // 失敗
			}
		}

		return true;  // 成功

#ifdef THREAD_LOCAL
	// Writerがロックしているはずなのに writer thread ID がない
	} else if (UNLIKELY((writer_cnt > 0) && (writer_thread_id == PTR_NULL))) {
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Writer thread ID is NULL despite the lock being held. This indicates an internal error in mRwLock.");
		SDL_SetError("Writer thread ID is NULL despite the lock being held. This indicates an internal error in mRwLock.");

	// Writerはロックしていないはずなのに writer thread ID がある
	} else if (UNLIKELY((writer_cnt == 0) && (writer_thread_id != PTR_NULL))) {
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Writer thread ID is present despite no active lock. This indicates an internal error in mRwLock.");
		SDL_SetError("Writer thread ID is present despite no active lock. This indicates an internal error in mRwLock.");

	// ロックされたWriterを別のスレッドからアンロックしようとした場合
	} else if (UNLIKELY(writer_cnt > 0)) {
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Attempted to release a writer lock not owned by this thread.");
		SDL_SetError("Attempted to release a writer lock not owned by this thread.");
#endif

	// 原因不明のReader内部破損を検出
	} else if (UNLIKELY(reader_cnt < 0)) {
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Reader count became negative. This indicates an internal error in mRwLock.");
		SDL_SetError("Reader count became negative. This indicates an internal error in mRwLock.");

	// 原因不明のWriter内部破損を検出
	} else if (UNLIKELY(writer_cnt < 0)) {
		SDL_LogCritical(MRWLOCK_LOG_CATEGORY_ERROR, "Writer count became negative. This indicates an internal error in mRwLock.");
		SDL_SetError("Writer count became negative. This indicates an internal error in mRwLock.");

	// WriterもReaderもロックされていない場合 (reader_cnt == writer_cnt == 0)
	} else {
		SDL_LogError(MRWLOCK_LOG_CATEGORY_ERROR, "Attempted to unlock an already unlocked RWLock.");
		SDL_SetError("Attempted to unlock an already unlocked RWLock.");
	}

	return false;  // 失敗
}
