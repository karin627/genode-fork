/*
 * \brief  Scheduler for executing Lx::Task objects
 * \author Sebastian Sumpf
 * \author Josef Soentgen
 * \author Norman Feske
 * \author Stefan Kalkowski
 * \date   2014-10-10
 */

/*
 * Copyright (C) 2014-2021 Genode Labs GmbH
 *
 * This file is distributed under the terms of the GNU General Public License
 * version 2 or later.
 */

/* Genode includes */
#include <base/entrypoint.h>
#include <base/log.h>
#include <base/sleep.h>
#include <base/thread.h>
#include <os/backtrace.h>

#include <lx_kit/env.h>
#include <lx_kit/task.h>

using namespace Genode;
using namespace Lx_kit;

bool debug_spin_dump = false;

void Scheduler::_idle_pre_post_process()
{
	if (!_idle)
		return;

	_current = _idle;
	_idle->run();
}


Task & Scheduler::current()
{
	if (!_current) {
		error("Lx_kit::Scheduler::_current is zero!");
		backtrace();
		sleep_forever();
	}

	return *_current;
}


bool Scheduler::active() const
{
	return _current != nullptr;
}


void Scheduler::add(Task &task)
{
	Task * prev = nullptr;
	Task * next = _present_list.first();

	for (; next; prev = next, next = prev->next()) {
		if (next->priority() >= task.priority())
			break;
	}
	_present_list.insert(&task, prev);
}


void Scheduler::remove(Task &task)
{
	_present_list.remove(&task);
}


void Scheduler::unblock_irq_handler()
{
	// bool found = false;
	for (Task * t = _present_list.first(); t; t = t->next()) {
		if (t->type() == Task::IRQ_HANDLER) {
			// Genode::log("DEBUG: Scheduler::unblock_irq_handler() - unblocking task '", t->name(), "'");
			t->unblock();
			// found = true;
		} 
		// else {
        // 	Genode::log("DEBUG: unblock_irq_handler() haven't found Task::IRQ_HANDLER");
    	// }
	}
	// if (!found)
		// Genode::error("DEBUG: unblock_irq_handler() found no Task::IRQ_HANDLEER");
}


void Scheduler::unblock_time_handler()
{
	for (Task * t = _present_list.first(); t; t = t->next()) {
		if (t->type() == Task::TIME_HANDLER) t->unblock();
	}
}


Task & Scheduler::task(void * lx_task)
{
	for (Task * t = _present_list.first(); t; t = t->next()) {
		if (t->lx_task() == lx_task)
			return *t;
	}
	error("Lx_kit::Scheduler cannot find task ", lx_task);
	sleep_forever();
}


void Scheduler::execute()
{
	/* sanity check that right thread & stack is in use */
	auto const thread = Genode::Thread::myself();
	if (!_ep.rpc_ep().myself(addr_t(&thread))) {
		Genode::error("Lx_kit::Scheduler called by invalid thread/stack ",
		              thread->name, " ",
		              Genode::Hex(thread->mystack().base), "-",
		              Genode::Hex(thread->mystack().top));
		Genode::backtrace();
		Genode::sleep_forever();
	}

	_execute();
}


/*
 * This signal handler function must only be called from within an EP
 * context, see check in 'execute()'.
 */
void Scheduler::_execute()
{
	_idle_pre_post_process();

	// static Task *last_task = nullptr;
    // static unsigned spin_count = 0;
	unsigned spin_round = 0;

	while (true) {
		bool at_least_one = false;

		for (Task * t = _present_list.first(); t; ) {

			Task *tmp = t;
			t = t->next();

			if (!tmp->destroy())
				continue;

			Genode::destroy(Lx_kit::env().heap, tmp);
		}

		// added by karin 4-5
		bool irq_ran = false;
        for (Task * t = _present_list.first(); t; t = t->next()) {
            if (t->type() == Task::IRQ_HANDLER && t->runnable()) {
				// if (last_task != t) {
                //     Genode::log("DEBUG: Scheduler::_execute() - Task switch -> '", t->name(), "'");
                //     last_task = t;
                //     spin_count = 0;
                // }
                
                // Genode::log("DEBUG: Scheduler::_execute() - Scheduler overriding priority. Executing: '", t->name(), "'");
                
                _current = t;
                t->run();
                at_least_one = true;
                irq_ran = true;
				spin_round = 0;
                break; 
            }
        }
		// 

		if (!irq_ran) {

			/* iterate over all tasks and run first runnable */
			for (Task * t = _present_list.first(); t; t = t->next()) {

				if (!t->runnable())
					continue;
				
				// added by karin 4-5
				// if (last_task == t) {
                //     spin_count++;
                //     if (spin_count % 10000 == 0) {
                //         Genode::log("DEBUG: Scheduler::_execute() - Task '", t->name(), "' is spinning RUNNABLE. count=", spin_count);
				// 		debug_spin_dump = true;
                //     }
                // } else {
                //     Genode::log("DEBUG: Scheduler::_execute() - Task switch -> '", t->name(), "'");
                //     last_task = t;
                //     spin_count = 0;
                // }
				// 
				if (!t->runnable())
					continue;

				/* update current before running task */
				_current = t;
				t->run();
				at_least_one = true;

				/* start over after one task was executed to preserve priority order */
				break;
			}
		}

		/* no task was runnable - quit scheduling (break endless loop) */
		if (!at_least_one)
			break;

		if (++spin_round > 100) {
            /* If run over 100 times, break from loop */
            Lx_kit::env().submit_signal();
            break; 
        }
	}

	_idle_pre_post_process();

	/* clear current as no task is running */
	_current = nullptr;
}


void Scheduler::schedule()
{
	Lx_kit::env().submit_signal();
}
