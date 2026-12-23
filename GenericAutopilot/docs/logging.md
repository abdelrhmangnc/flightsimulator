# Logs and reports

A run writes these files to the log directory, replacing files with the same names.

| File | Content | Identical for repeated simulated runs |
|---|---|---|
| `properties.csv` | Recorded property values | Yes |
| `events.csv` | State changes, faults, and data problems | Yes |
| `report.txt` | Event counts and component health at the end | Yes |
| `configuration.txt` | Input files with checksums, all resolved settings, execution order | Yes |
| `timing-events.csv` | Deadline overruns and late ticks | No |
| `timing.csv` | Execution time per component, total schedule slip | No |

"Identical" assumes the same program, configuration, and paths. A run that `max-deadline-overruns`
stops early depends on timing, and is an exception.

## properties.csv

`time-ns,property,type,unit,value,quality`, one row per property and recording time.

- `time-ns` is the start of the tick. Values are those at the end of that tick, in SI units.
- `quality` is `valid`, `invalid`, or `never-written`. An invalid row shows the last good value. Whether
  a value is stale depends on the reader, so staleness appears in `events.csv` instead.
- A `vector3` (`x y z`) or `attitude` (`w x y z`) is one value, with spaces between its numbers.
- Numbers are written so that reading them back gives exactly the same value. Text is quoted.
- After `System::reset` time starts again at zero in the same file.

The same format can be replayed. In the simulation file, `<replay id="drive" file="drive.csv"/>` creates
component type `replay.drive`, with an output `rover-speed` for property `/rover/speed`. Only
`float64`, `vector3`, and `attitude` rows are replayed. A log that contains a reset is rejected, because its time goes backwards.

To get one column per property in Python:
`pandas.read_csv("properties.csv").pivot(index="time-ns", columns="property", values="value")`.

## Plots

`python3 tools/plot_run.py <log directory>` draws `properties.csv` as a web page, `plots.html`, in the same
directory. `--open` also shows it in the browser, and `--output` chooses another file. The page is
complete in itself, so it can be sent to somebody else.

- Properties with the same last name, type, and unit share a chart, for example `/true/height` and
  `/measured/height`. Others share one with up to two neighbors of the same type and unit.
- A property under `/target` is a dashed line. `/true`, `/measured`, and `/demand` have the same color everywhere.
- Angles are in degrees, and an attitude is drawn as yaw, pitch, and roll.
- `north` and `east` beside each other, or a vector named `ned`, also give a map.
- A line has a gap where the value was not valid. Text is not drawn, and the page says so.
- A log that contains a reset is refused, because its time goes backwards.

Only what the logging file records can be drawn.

## events.csv

`time-ns,severity,event,source,property,detail,value`. The meaning of `detail`:

| Event | `detail` |
|---|---|
| state changed, transition rejected (source `framework`) | `System_state`: 0 created, 1 configured, 2 initialized, 3 running, 4 paused, 5 faulted, 6 shut down |
| transition rejected (source is a component) | `Component_operation`, in the order of its declaration |
| component fault, write rejected, external write rejected, log write failed | `Status_code`, in the order of its declaration |
| health changed | The component's own detail code. Severity tells the new health: info is healthy, warning degraded, error failed |
| deadline overrun, tick slip | Nanoseconds |
| log records dropped | Number dropped in that tick |

`value` is the rejected number, for rejected writes only. It is 0 if the property is not a `float64`.

## When something goes wrong

- The queue holds the values of one tick. If `queue-capacity` is too small, the rest are dropped, an event
  is recorded, and the report shows the total.
- After the first failed write, nothing more is written to the CSV files. One event is recorded and
  `System::log_status()` returns the error. The run continues.
- Files are written on the main thread after the components have run. A slow disk can therefore make a
  tick late in wall-clock mode, but cannot change results.
- Data reaches the disk at shutdown at the latest. If the process is killed, the last part is lost.
