# Two-string guitar exploration

Start with **`Two string guitar architecture.md`**, distributed alongside this file, for the researched architecture, music tradeoffs, source links, and phased plan. `research-notes/` holds the supporting research; `review.md` records the independent review and verification limits.

Open **`prototype/index.html`** in Chrome or Edge for the separate, runnable score simulator. It needs no installation or internet. E4/B3 is the initial user-configured target; string 2 tuning is editable, with alternate scenarios for comparing range and assignment. Every motion is an illustrative simulation with unknown physical feasibility. It has no hardware connection or motor commands.

Open **`prototype/microphone.html`** for the separate local signal inspector. Capture starts only after an explicit Enable action. Real input is never presented as proof that simulated notes were played, and mixed two-string audio is never called a verified dyad. Details and test commands are in `prototype/README.md`.

The **`control/`** folder is a separate host-testable control design. Read its own `README.md` before using it. It is not installed firmware or a hardware-tested system. The current single-string controller remains independent.

The intended distributed location is `C:\Users\nuamy\Desktop\self playing guitar 2\next\two-string`. Nothing here requires changing the current single-string website, firmware, or calibration.
