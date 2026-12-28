# Electrical Library

[Open the library](https://pranjalshishir-24.github.io/electrical-library/) or download `index.html` and open it offline in a browser with WebAssembly enabled.

The 120 calculators use [a C11 engine](electrical.c) compiled to WebAssembly. HTML, CSS and JavaScript handle the interface, field validation, unit conversion, diagrams, plots and worked explanations.

## Follow a calculation

Search for `case 0` inside `calculate` to study the voltage divider. The inputs are supply voltage in volts and two resistances in kiloohms. The call below uses a 12 V supply and two 1 kΩ resistors.

```c
int count = calculate(0, 12, 1, 1, 0, 0, 0);
if (count == 3) {
    double voltage = result(0);  // 6 V
    double current = result(1);  // 6 mA
    double percent = result(2);  // 50%
}
```

IDs follow the website menu order starting at zero. Unused inputs are zero. A negative return value indicates an error. Read the results before the next call. The number converter uses `convert_number` and text buffers to preserve all 64 bits. The waveform generator calls `sample` for each plotted point.

## Rebuild after editing C

Install Zig 0.14.1 and put it on your PATH. From this folder in PowerShell run `.\build.ps1`. Open the updated `index.html` and check the affected tools. If you change a formula, update the matching explanation in the HTML too. Commit the source and regenerated page together so GitHub Pages serves the changes.
