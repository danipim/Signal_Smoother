\# Signal Smoother performance log



One entry per change, added at the bottom in the order you make the changes.

Before = the After numbers of the previous entry (for entry 1, the numbers in docs/BASELINE\_REPORT.md). After = this change.

us = microseconds. Frame time min / max / mean are over the first 1000 frames.



\## Entry template (copy it to the bottom for each change, then fill it in)



\### Entry N: (suspect category), (what changed)



\- Commit: \_\_\_\_

\- Suspect category (one of the six from the handout): \_\_\_\_

\- What I changed (one sentence): \_\_\_\_

\- Optimization level: \_\_\_\_

\- Screenshot: docs/evidence/\_\_\_\_.png



| Measure | Before | After |

|---------|--------|-------|

| us\_generate | | |

| us\_filter | | |

| us\_level | | |

| Frame time min / max / mean | | |

| us\_worst | | |

| misses | | |

| CPU (Central Processing Unit) idle % | | |

| g\_level\_frame100 (output check) | | |



\- Gain: \_\_\_\_ us of mean frame time

\- Cause (which work no longer happens, or happens faster, and where in the code): \_\_\_\_

\- Why it worked, in my own words: \_\_\_\_



\## Categories with no code change (one sentence each, handout section 5)



\- Code added to measure or debug: \_\_\_\_

