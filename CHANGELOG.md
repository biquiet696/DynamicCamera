# Changelog

## 0.3.1 - first public release
* No log file; the `Debug` setting is gone (development builds only: `./build.sh dev`).
* `DynamicCamera.ini` is in English.
* Shake from 120 mph (193 km/h), half at 155 mph, full at 190 mph (306 km/h); camera thrown around by up to 12 cm (was 8).

## 0.3.0
* Shake reworked into wind buffeting: quick random jolts (~11 Hz) over a slower drift instead of a slow, even wobble, and the camera itself is thrown sideways and up and down around the car (new `Move`, 8 cm at full).
* The shake now grows evenly (linearly) from StartSpeed to FullSpeed, so it is noticeable sooner.

## 0.2.2
* Shake twice as strong: 0.9 degrees at full speed (was 0.45).

## 0.2.1
* Shake starts at 225 km/h (140 mph) and grows up to full strength at 320 km/h (200 mph); strength 0.45 degrees (was 0.35).

## 0.2.0
* Stronger, quicker roll after the first in-game test: 5 degrees per g (was 3), up to 6 degrees (was 4), smoothing 0.25 s (was 0.35).
* Shake starts at 120 km/h and is full at 250 km/h (was 160 and 320), strength 0.35 degrees (was 0.25): the old range was above most cars' top speed.
* Camera numbers confirmed in game: 0 bumper, 1 hood, 2 near chase, 3 far chase.

## 0.1.0 - first test build
* Roll in turns from sideways g, faded in by speed, limited and smoothed.
* Shake at speed (smooth sine waves on pitch, yaw and roll).
* Effects for selected cameras only, toggle key, log with the camera number on every camera change, debug log.
