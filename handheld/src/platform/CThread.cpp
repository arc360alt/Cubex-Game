/*
 *  CThread.cpp
 *  oxeye
 *
 *  Created by aegzorz on 2007-02-09.
 *  Copyright 2007 Mojang AB. All rights reserved.
 *
 */

#include "CThread.h"
#if !defined(WIN32) || defined(POSIX)
#include <unistd.h>
#endif



	CThread::CThread( pthread_fn threadFunc, void* threadParam )
	{
	#if defined(WIN32) && !defined(POSIX)
		mp_threadFunc = (LPTHREAD_START_ROUTINE) threadFunc;
		
		m_threadHandle = CreateThread(
			NULL,				// pointer to security attributes
			NULL,               // initial thread stack size
			mp_threadFunc,		// pointer to thread function
			threadParam,        // argument for new thread
			NULL,               // creation flags
			&m_threadID        // pointer to receive thread ID
		);
	#endif
	#if defined(LINUX) || defined(ANDROID) || defined(__APPLE__) || defined(POSIX)
		mp_threadFunc = (pthread_fn)threadFunc;
		m_started = false;

		pthread_attr_init(&m_attributes);
		pthread_attr_setdetachstate(&m_attributes, PTHREAD_CREATE_JOINABLE);
		if (pthread_create(&m_thread, &m_attributes, mp_threadFunc, threadParam) == 0)
			m_started = true;
	#endif
	#ifdef MACOSX
		mp_threadFunc = (TaskProc) threadFunc;
	
		MPCreateTask(
			mp_threadFunc,		// pointer to thread function
			threadParam,		// argument for new thread
			0,					// initial thread stack size
			NULL,				// queue id
			NULL,				// termination param 1
			NULL,				// termination param 2
			0,					// task options
			&m_threadID			// pointer to receive task ID
		);
	#endif
	}
	
	void CThread::sleep( const unsigned int millis )
	{
		#if defined(WIN32) && !defined(POSIX)
			Sleep( millis );
		#else
			// (everything else: the dedicated server defines none of LINUX,
			// ANDROID or POSIX, and used to not sleep at all, spinning a core)
			usleep(millis * 1000);
		#endif
	}

	CThread::~CThread()
	{
	#if defined(WIN32) && !defined(POSIX)
		TerminateThread(m_threadHandle, 0);
	#endif
	#if defined(LINUX) || defined(ANDROID) || defined(__APPLE__) || defined(POSIX)
		if (m_started)
			pthread_join(m_thread, NULL);
		pthread_attr_destroy(&m_attributes);
	#endif
	}


