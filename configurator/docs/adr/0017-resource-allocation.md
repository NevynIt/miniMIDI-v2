# Separate wiring feasibility from firmware allocation

The Hardware Designer defines physical connections and checks which implementations are feasible given the combined constraints. It records fixed reservations and flags choices that depend on firmware. The Firmware Designer makes the final allocation of PIO, DMA, memory and processor resources.
