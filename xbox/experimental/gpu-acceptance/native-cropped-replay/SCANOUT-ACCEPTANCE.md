# Private scanout acceptance

This proof-only source is opt-in. The preceding runtime did not pass
full-frame emulated scanout or the role change; this corrected source
has not yet passed a private runtime. Do not treat fixture results as
gameplay pacing, stock Xbox evidence, or a safe asynchronous fence.

The HAL is the sole display writer. A VBlank indication or PCRTC
readback does not establish selected display ownership. The ticket's
CPU handback keeps former GPU backing through two distinct later
IRQ-gated observations and a held observation window. Retire GPU and
display ownership separately; quarantine on ambiguous ownership.

Acceptance requires independent full-size composed samples from the
actual selected backing (two consecutive successful swaps in each
held window), exact alpha and depth, the agreed native RGB envelope,
margins and correct channels, the final held CPU owner, and memory
accounting after retirement. Neither an unpresented buffer nor a
fallback without backing attribution satisfies this. The continued
gameplay performance and physical display lifetime still need
separate evidence.
