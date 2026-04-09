/*
 * \brief  Lx_emul backend for interrupts
 * \author Stefan Kalkowski
 * \date   2021-04-22
 */

/*
 * Copyright (C) 2021 Genode Labs GmbH
 *
 * This file is distributed under the terms of the GNU General Public License
 * version 2 or later.
 */

#include <lx_emul/irq.h>
#include <lx_kit/env.h>

extern "C" void lx_emul_irq_unmask(unsigned int irq)
{
	bool found = false;
	Lx_kit::env().devices.for_each([&] (Lx_kit::Device &d) {
		Genode::log("TRACE DDE: Checking Lx_kit::Device for IRQ ", irq);
		if (d.irq_unmask(irq)) {
			Genode::log("TRACE DDE: Device claimed and unmasked IRQ: ", irq);
			found = true; 
		} 
	});

	if (!found)
		Genode::error("irq ", irq, " unavailable");
}


extern "C" void lx_emul_irq_mask(unsigned int irq)
{
	Lx_kit::env().devices.for_each([&] (Lx_kit::Device &d) {
		d.irq_mask(irq); });
}


extern "C" void lx_emul_irq_ack(unsigned int irq)
{
	Lx_kit::env().devices.for_each([&] (Lx_kit::Device &d) {
		d.irq_ack(irq); });
}


extern "C" int lx_emul_pending_irq()
{
	int pending_irq = -1;

	Lx_kit::env().devices.for_each([&] (Lx_kit::Device &d) {
		if (pending_irq == -1)
			pending_irq = d.pending_irq();
	});

	return pending_irq;
}
