# Obtain Steinberg ASIO SDK for the Standalone build

Type: task
Status: resolved
Blocked by: 

## Question

HITL task. Download the ASIO SDK from Steinberg (license agreement required, not redistributable), extract to D:\SDKs\asiosdk so that D:\SDKs\asiosdk\common\iasiodrv.h exists. Record the path here when done. Needed only for the JUCE Standalone target (JUCE_ASIO=1); the VST3 in REAPER uses REAPER's ASIO.

## Answer

Closed, out of scope: JUCE ≥ 8.0.11 bundles the ASIO headers under GPLv3 (see ticket 04). `JUCE_ASIO=1` is enough for the Standalone target. No download.
