/**
 * @file posix.c  WIN32 thread implementation
 *
 * Copyright (C) 2022 Sebastian Reimers
 */

#include <time.h>
#include <process.h>
#include <re_types.h>
#include <re_mem.h>
#include <re_list.h>
#include <re_tmr.h>
#include <re_thread.h>


#define DEBUG_MODULE "thread"
#define DEBUG_LEVEL 5
#include <re_dbg.h>

#define TSS_DESTRUCTOR_MAX 64

static struct tss_dtor_entry {
	tss_t key;
	tss_dtor_t dtor;
} tss_dtor_tbl[TSS_DESTRUCTOR_MAX];


struct thread {
	thrd_start_t func;
	void *arg;
};


static int dtor_register(tss_t key, tss_dtor_t dtor)
{
	int i;

	for (i = 0; i < TSS_DESTRUCTOR_MAX; i++) {
		if (!tss_dtor_tbl[i].dtor)
			break;
	}

	if (i >= TSS_DESTRUCTOR_MAX) {
		DEBUG_WARNING("thread: max tss destructors reached\n");
		return ENOMEM;
	}

	tss_dtor_tbl[i].key  = key;
	tss_dtor_tbl[i].dtor = dtor;

	return 0;
}


static void tss_dtor_destruct(void)
{
	void *val;

	for (int i = 0; i < TSS_DESTRUCTOR_MAX; i++) {
		if (!tss_dtor_tbl[i].dtor)
			continue;
		val = tss_get(tss_dtor_tbl[i].key);
		if (val) {
			tss_dtor_tbl[i].dtor(val);
			tss_dtor_tbl[i].dtor = NULL;
		}
	}
}


static unsigned __stdcall thrd_handler(void *p)
{
	struct thread th = *(struct thread *)p;
	int err;

	mem_deref(p);
	err = th.func(th.arg);

	tss_dtor_destruct();

	return err;
}


int thrd_create(thrd_t *thr, thrd_start_t func, void *arg)
{
	struct thread *th;
	int err = thrd_success;
	uintptr_t handle;

	if (!thr || !func)
		return thrd_error;

	th = mem_alloc(sizeof(struct thread), NULL);
	if (!th)
		return thrd_nomem;

	th->func = func;
	th->arg	 = arg;

	unsigned id = 0;
	handle = _beginthreadex(NULL, 0, thrd_handler, th, 0, &id);
	if (handle == 0) {
		if (errno == EAGAIN || errno == EACCES) {
			err = thrd_nomem;
			goto out;
		}
		err = thrd_error;
		goto out;
	}

	thr->hdl = (HANDLE)handle;
	thr->id	 = id;
out:
	if (err)
		mem_deref(th);

	return err;
}


int thrd_equal(thrd_t lhs, thrd_t rhs)
{
	return lhs.id == rhs.id;
}


thrd_t thrd_current(void)
{
	/* GetCurrentThread() returns only a pseudo handle and can not used
	 * within other threads */
	thrd_t t = {.hdl = GetCurrentThread(), .id = GetCurrentThreadId()};
	return t;
}


int thrd_detach(thrd_t thr)
{
	CloseHandle(thr.hdl);
	return thrd_success;
}


int thrd_join(thrd_t thr, int *res)
{
	DWORD w, code;

	w = WaitForSingleObject(thr.hdl, INFINITE);
	if (w != WAIT_OBJECT_0)
		return thrd_error;

	if (res) {
		if (!GetExitCodeThread(thr.hdl, &code)) {
			CloseHandle(thr.hdl);
			return thrd_error;
		}
		*res = (int)code;
	}

	CloseHandle(thr.hdl);
	return thrd_success;
}


#if _WIN32_WINNT >= 0x0600
struct impl_call_once_param {
	void (*func)(void);
};
static BOOL CALLBACK call_once_callback(PINIT_ONCE InitOnce, PVOID Parameter,
					PVOID *Context)
{
	struct impl_call_once_param *param = Parameter;
	(void)InitOnce;
	(void)Context;

	param->func();

	return true;
}


void call_once(once_flag *flag, void (*func)(void))
{
	struct impl_call_once_param param;
	param.func = func;
	InitOnceExecuteOnce(flag, call_once_callback, (PVOID)&param, NULL);
}
#else
/* (0: not run, 1: running, 2: done; the others wait for it) */
void call_once(once_flag *flag, void (*func)(void))
{
	if (flag->state == 2)
		return;
	if (InterlockedCompareExchange(&flag->state, 1, 0) == 0) {
		func();
		InterlockedExchange(&flag->state, 2);
		return;
	}
	while (flag->state != 2)
		Sleep(0);
}
#endif


void thrd_exit(int res)
{
	_endthreadex((unsigned)res);
}


static uint32_t abs2ms(const struct timespec *ts)
{
	struct timespec now;
	if (!ts)
		return 0;

	uint64_t abs_ms = (ts->tv_sec * 1000U) + (ts->tv_nsec / 1000000L);

	tmr_timespec_get(&now, 0);
	uint64_t now_ms = (now.tv_sec * 1000U) + (now.tv_nsec / 1000000L);

	return (abs_ms > now_ms) ? (uint32_t)(abs_ms - now_ms) : 0;
}


#if _WIN32_WINNT >= 0x0600
int cnd_init(cnd_t *cnd)
{
	if (!cnd)
		return thrd_error;

	InitializeConditionVariable(cnd);

	return thrd_success;
}


int cnd_signal(cnd_t *cnd)
{
	if (!cnd)
		return thrd_error;

	WakeConditionVariable(cnd);

	return thrd_success;
}


int cnd_broadcast(cnd_t *cnd)
{
	if (!cnd)
		return thrd_error;

	WakeAllConditionVariable(cnd);

	return thrd_success;
}


int cnd_wait(cnd_t *cnd, mtx_t *mtx)
{
	if (!cnd || !mtx)
		return thrd_error;

	SleepConditionVariableCS(cnd, mtx, INFINITE);

	return thrd_success;
}


int cnd_timedwait(cnd_t *cnd, mtx_t *mtx, const struct timespec *abstime)
{
	if (!cnd || !mtx || !abstime)
		return thrd_error;

	if (SleepConditionVariableCS(cnd, mtx, abs2ms(abstime)))
		return thrd_success;

	return (GetLastError() == ERROR_TIMEOUT) ? thrd_timedout : thrd_error;
}


void cnd_destroy(cnd_t *cnd)
{
	if (!cnd)
		return;
	/* do nothing */
}
#else
/* Windows before Vista: a waiter counts itself in, lets go of the mutex
   and waits for the semaphore; a signal releases it once for one waiter,
   a broadcast once for each.  A waiter that times out after it was
   released leaves the semaphore's count for another, which then wakes
   for nothing (as a condition variable may) */
int cnd_init(cnd_t *cnd)
{
	if (!cnd)
		return thrd_error;

	cnd->sema = CreateSemaphoreA(NULL, 0, 0x7fffffff, NULL);
	if (!cnd->sema)
		return thrd_error;
	InitializeCriticalSection(&cnd->lock);
	cnd->waiters = 0;

	return thrd_success;
}


int cnd_signal(cnd_t *cnd)
{
	if (!cnd)
		return thrd_error;

	EnterCriticalSection(&cnd->lock);
	if (cnd->waiters > 0) {
		--cnd->waiters;
		ReleaseSemaphore(cnd->sema, 1, NULL);
	}
	LeaveCriticalSection(&cnd->lock);

	return thrd_success;
}


int cnd_broadcast(cnd_t *cnd)
{
	if (!cnd)
		return thrd_error;

	EnterCriticalSection(&cnd->lock);
	if (cnd->waiters > 0) {
		ReleaseSemaphore(cnd->sema, cnd->waiters, NULL);
		cnd->waiters = 0;
	}
	LeaveCriticalSection(&cnd->lock);

	return thrd_success;
}


static int cnd_wait_ms(cnd_t *cnd, mtx_t *mtx, DWORD ms)
{
	DWORD w;

	EnterCriticalSection(&cnd->lock);
	++cnd->waiters;
	LeaveCriticalSection(&cnd->lock);

	LeaveCriticalSection(mtx);
	w = WaitForSingleObject(cnd->sema, ms);
	if (w != WAIT_OBJECT_0) {
		EnterCriticalSection(&cnd->lock);
		if (cnd->waiters > 0)
			--cnd->waiters;
		LeaveCriticalSection(&cnd->lock);
	}
	EnterCriticalSection(mtx);

	if (w == WAIT_OBJECT_0)
		return thrd_success;

	return (w == WAIT_TIMEOUT) ? thrd_timedout : thrd_error;
}


int cnd_wait(cnd_t *cnd, mtx_t *mtx)
{
	if (!cnd || !mtx)
		return thrd_error;

	return cnd_wait_ms(cnd, mtx, INFINITE);
}


int cnd_timedwait(cnd_t *cnd, mtx_t *mtx, const struct timespec *abstime)
{
	if (!cnd || !mtx || !abstime)
		return thrd_error;

	return cnd_wait_ms(cnd, mtx, abs2ms(abstime));
}


void cnd_destroy(cnd_t *cnd)
{
	if (!cnd)
		return;

	CloseHandle(cnd->sema);
	DeleteCriticalSection(&cnd->lock);
}
#endif


int mtx_init(mtx_t *mtx, int type)
{
	(void)type;

	if (!mtx)
		return thrd_error;

	InitializeCriticalSection(mtx);

	return thrd_success;
}


int mtx_lock(mtx_t *mtx)
{
	if (!mtx)
		return thrd_error;

	EnterCriticalSection(mtx);

	return thrd_success;
}


int mtx_trylock(mtx_t *mtx)
{
	if (!mtx)
		return thrd_error;

#if _WIN32_WINNT >= 0x0500
	return TryEnterCriticalSection(mtx) ? thrd_success : thrd_busy;
#else
	/* (Windows 9x has no TryEnterCriticalSection: NT's alone) */
	{
		typedef BOOL (WINAPI *try_fn)(LPCRITICAL_SECTION);
		static try_fn fn;
		static volatile LONG looked;

		if (!looked) {
			fn = (try_fn)(void *)GetProcAddress(
				GetModuleHandleA("kernel32.dll"),
				"TryEnterCriticalSection");
			InterlockedExchange(&looked, 1);
		}
		if (!fn)
			return thrd_error;
		return fn(mtx) ? thrd_success : thrd_busy;
	}
#endif
}


int mtx_unlock(mtx_t *mtx)
{
	if (!mtx)
		return thrd_error;

	LeaveCriticalSection(mtx);

	return thrd_success;
}


void mtx_destroy(mtx_t *mtx)
{
	if (!mtx)
		return;

	DeleteCriticalSection(mtx);
}


int tss_create(tss_t *key, tss_dtor_t destructor)
{
	int err;

	if (!key)
		return thrd_error;

	*key = TlsAlloc();
	if (*key == TLS_OUT_OF_INDEXES)
		return thrd_error;

	if (!destructor)
		return thrd_success;

	err = dtor_register(*key, destructor);
	if (err) {
		TlsFree(*key);
		return thrd_error;
	}

	return thrd_success;
}


void *tss_get(tss_t key)
{
	return TlsGetValue(key);
}


int tss_set(tss_t key, void *val)
{
	return TlsSetValue(key, val) ? thrd_success : thrd_error;
}


void tss_delete(tss_t key)
{
	TlsFree(key);
}
