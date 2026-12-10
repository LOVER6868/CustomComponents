# Optional candidate — revived fighter transform view deadlock

This is a targeted source candidate, NOT a verified Android fix. Back up CustomComponents before merging. Rebuild only if testing this existing module correction; no new module.

Observed: native card 140 was revived by Crocusdile, then Web Lab reconstructed Sunnier-Shroom transformation. Phone logged STILL_WAITING id=140 frames=1800 with distinct mapped and blocked pointers, retired=0, inflight=0, queue=1. The existing deferred-create guard requires no mapping before release even for a stock replacement. The original log did not record the replacement flag.

Policy permits the stock replacement path when the current live mapped view is distinct from the old retirement entry, no outstanding create exists, and no earlier same-ID deferred item exists. Ordinary creates retain existing protection. Stock callback and replacement flag are preserved. No manual unmapping or destruction. Stale destroyed retirement entries are reaped even if no requests are queued. New diagnostic includes replacement flag.

The C++17 pure policy test compiled and passed. The full BNM/Android module has not been compiled or exercised on a device here. Test ordinary revival, revive then transform, hand return, repeated revival, and multiple simultaneous creates. Stop and revert if overlapping create/map failures appear. If the actual stalled request is not a replacement, this candidate deliberately does not bypass that guard; collect the new STILL_WAITING diagnostic.
