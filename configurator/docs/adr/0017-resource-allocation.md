# Separate wiring feasibility from firmware allocation

The Hardware Designer defines physical connections and checks which implementations are feasible given the combined constraints. It records fixed reservations and flags choices that depend on firmware. The Firmware Designer makes the final allocation of PIO, DMA, memory and processor resources.

Before resources are assigned, use the selected hardware profile to check the full set of bus signals together. For I²C, check whether SDA and SCL can use the same native controller. If they cannot, check the pin constraints of supported PIO implementations. Identify configurations that require PIO and leave final allocation to firmware design. The mere presence of PIO does not establish feasibility. When pins are still open, use these constraints to guide suggestions.
