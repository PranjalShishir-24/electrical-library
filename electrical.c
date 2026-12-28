/* Electrical Library — C11 calculator engine
 * Compiles as a native C library or a WebAssembly reactor.
 * Input units follow the field comments. Each calculator returns its result
 * count, or a negative status if the input is outside its model.
 */
#include <math.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __wasm__
#define API(name) __attribute__((export_name(#name)))
#else
#define API(name)
#endif

static const double pi = 3.14159265358979323846;
static double results[4];
static char digits[65], converted[3][65];

API(result) double result(unsigned i) {
    return i < 4 ? results[i] : NAN;
}

/* Integer conversion is separate so 64-bit values never pass through double. */
API(input_text) char *input_text(void) { return digits; }
API(output_text) const char *output_text(unsigned i) {
    return i < 3 ? converted[i] : NULL;
}
API(convert_number) int convert_number(unsigned mode, unsigned length) {
    const unsigned bases[] = {10, 2, 16};
    const char alphabet[] = "0123456789ABCDEF";
    if (mode > 2 || !length || length > 64) return -1;
    unsigned base = bases[mode];
    uint64_t number = 0;
    for (unsigned i = 0; i < length; i++) {
        unsigned ch = (unsigned char)digits[i];
        if (ch >= 'a' && ch <= 'f') ch -= 'a' - 'A';
        unsigned digit;
        if (ch >= '0' && ch <= '9') digit = ch - '0';
        else if (ch >= 'A' && ch <= 'F') digit = ch - 'A' + 10;
        else return -1;
        if (digit >= base) return -1;
        if (number > (UINT64_MAX - digit) / base) return -2;
        number = number * base + digit;
    }
    for (unsigned j = 0; j < 3; j++) {
        uint64_t value = number;
        char reverse[64];
        unsigned count = 0;
        do {
            reverse[count++] = alphabet[value % bases[j]];
            value /= bases[j];
        } while (value);
        for (unsigned k = 0; k < count; k++)
            converted[j][k] = reverse[count - k - 1];
        converted[j][count] = '\0';
    }
    return 3;
}

API(logic_gate) int logic_gate(int gate, int a, int b) {
    if ((unsigned)a > 1 || (unsigned)b > 1) return -1;
    const int outputs[] = {a & b, a | b, a ^ b, !(a & b), !(a | b), !(a ^ b), !a};
    return (unsigned)gate < 7 ? outputs[gate] : -1;
}

/* Each four-bit mask selects the minimum sum of products for AB=00,01,10,11. */
API(simplify) const char *simplify(unsigned mask) {
    static const char *const terms[] = {
        "0","¬A¬B","¬AB","¬A","A¬B","¬B","¬AB + A¬B","¬A + ¬B",
        "AB","¬A¬B + AB","B","¬A + B","A","A + ¬B","A + B","1"
    };
    return mask < 16 ? terms[mask] : NULL;
}

API(rc_voltage) double rc_voltage(int discharge, double volts, double tau_count) {
    return volts * (discharge ? exp(-tau_count) : -expm1(-tau_count));
}
API(filter_gain) double filter_gain(int high_pass, double ratio) {
    return (high_pass ? ratio : 1.0) / hypot(1, ratio);
}

/* Cycles are dimensionless. The same sample function drives both plots. */
API(sample) double sample(int shape, double cycles, double k) {
    double u = cycles - floor(cycles);
    double t = 2 * pi * u, m = k / 100;
    switch (shape) {
        case 0: return sin(t);
        case 1: return u < 0.5 ? 1 : -1;
        case 2: return 1 - 4 * fabs(u - 0.5);
        case 3: return cos(t);
        case 4: return 2*u - 1;
        case 5: return 1 - 2*u;
        case 6: return u < m ? 1 : 0;
        case 7: return fmin(1, fmax(-1, 2 - 8*fabs(u - 0.5)));
        case 8: return fmax(0, sin(t));
        case 9: return fabs(sin(t));
        case 10: return expm1(-k*u) / expm1(-k);
        case 11: return exp(-k*u);
        case 12: return exp(-0.5 * pow((u - 0.5)/m, 2));
        case 13: return exp(-k*u) * sin(4*t);
        case 14: return (1 + m*cos(t)) * cos(6*t) / (1+m);
        case 15: return sin(6*t + k*sin(t));
        case 16: return (sin(t) + m*sin(3*t)) / (1+m);
        case 17: return sin(2*pi*(u + 4*u*u));
        default: return NAN;
    }
}
API(repeats) int repeats(int shape, double k) {
    if (shape == 9) return 2;
    return (shape == 14 || shape == 15) && k == 0 ? 6 : 1;
}
static int waveform(int shape, double amp, double hz, double offset, double k) {
    if (offset - amp == offset || offset + amp == offset) return -7;
    const int count = 12000;
    double sum = 0, squares = 0, low = INFINITY, high = -INFINITY;
    for (int i = 0; i < count; i++) {
        double v = offset + amp * sample(shape, (i + 0.5)/count, k);
        sum += v;
        squares += v*v;
        low = fmin(low, v);
        high = fmax(high, v);
    }
    results[0] = 1000 / hz / repeats(shape, k);
    results[1] = sqrt(squares/count);
    results[2] = fabs(sum/count) < amp*1e-13 ? 0 : sum/count;
    results[3] = high - low;
    if (shape <= 5 || shape == 7) results[3] = 2 * amp;
    if (shape == 6 || (shape >= 8 && shape <= 10)) results[3] = amp;
    if (shape == 11) results[3] = -amp * expm1(-k);
    if (shape == 6) {
        double duty = k/100;
        results[1] = hypot((offset+amp)*sqrt(duty), offset*sqrt(1-duty));
        results[2] = offset + amp*duty;
    }
    return 4;
}

/* Calculator IDs match the website catalogue. Unused arguments are zero.
 * Read a result before starting the next calculation. */
API(calculate) int calculate(int id, double a, double b, double c,
                             double d, double e, double f) {
    if (!isfinite(a) || !isfinite(b) || !isfinite(c) ||
        !isfinite(d) || !isfinite(e) || !isfinite(f)) return -1;
    double *r = results;
    switch (id) {
    case 0: /* Voltage divider: supply V, upper and lower kΩ */
        r[0] = a*c/(b+c);
        r[1] = a/(b+c);
        r[2] = 100*c/(b+c);
        return 3;
    case 1: /* Ohm's law: unknown, voltage, resistance, current */
        if (a == 0) d = b/c;
        else if (a == 1) b = d*c;
        else if (a == 2) c = b/d;
        else return -1;
        r[0] = b; r[1] = d; r[2] = c; r[3] = b*d;
        return 4;
    case 2: /* Resistor networks: R1, R2 in ohms */
        r[0] = a+b; r[1] = 1/(1/b+1/a);
        return 2;
    case 3: /* Four-band resistor: zero-based colour choices */
        r[0] = (10*(a+1)+b)*pow(10,c);
        r[1] = 0.95*r[0]; r[2] = 1.05*r[0];
        return 3;
    case 4: /* Single phase: RMS volts, RMS amperes, power factor */
        r[0] = a*b*c; r[1] = a*b*sqrt(1-c*c); r[2] = a*b;
        return 3;
    case 5: /* RC: discharge flag, volts, kΩ, µF */
        r[0] = c*d; r[1] = rc_voltage(a!=0,b,1); r[2] = rc_voltage(a!=0,b,5);
        return 3;
    case 6: /* Waveform: phase does not change full-cycle statistics */
        if (a < 0 || a > 17 || a != floor(a)) return -1;
        return waveform((int)a,b,c,e,f);
    case 7: /* RC filter: high-pass flag, kΩ, nF, test Hz */
        r[0] = 1e6/(2*pi*b*c);
        r[1] = filter_gain(a!=0,d/r[0]);
        r[2] = 20*log10(r[1]);
        return 3;
    /* ID 8 uses convert_number to preserve all 64 bits. */
    case 9:
        if (a<0 || a>6 || b<0 || b>1 || c<0 || c>1) return -1;
        r[0] = logic_gate((int)a,(int)b,(int)c);
        return 1;
    case 10: /* Pass the mask to simplify for the expression. */
        r[0] = a+2*b+4*c+8*d;
        return 1;

    case 11: /* Current divider */
        /* a = Total current (A), b = R₁ (Ω), c = R₂ (Ω) */
        r[0] = a*c/(b+c); /* Branch 1 (A) */
        r[1] = a*b/(b+c); /* Branch 2 (A) */
        return 2;

    case 12: /* Loaded divider */
        /* a = Supply (V), b = Upper (Ω), c = Lower (Ω), d = Load (Ω) */
        r[0] = a/(1+b/c+b/d); /* Output (V) */
        r[1] = a/(1+b/c+b/d)/d; /* Load current (A) */
        return 2;

    case 13: /* Thévenin to Norton */
        /* a = Open circuit (V), b = Source (Ω), c = Load (Ω) */
        r[0] = a/b; /* Norton current (A) */
        r[1] = a*c/(b+c); /* Load voltage (V) */
        return 2;

    case 14: /* Maximum power transfer */
        /* a = Source (V), b = Internal (Ω) */
        r[0] = b; /* Matched load (Ω) */
        r[1] = a*a/(4*b); /* Maximum power (W) */
        return 2;

    case 15: /* Wheatstone bridge */
        /* a = Supply (V), b = Left upper (Ω), c = Left lower (Ω), d = Right upper (Ω), e = Right lower (Ω) */
        r[0] = a*(c/(b+c)-e/(d+e)); /* Difference (V) */
        return 1;

    case 16: /* Delta to star */
        /* a = AB (Ω), b = BC (Ω), c = CA (Ω) */
        r[0] = a*c/(a+b+c); /* A (Ω) */
        r[1] = a*b/(a+b+c); /* B (Ω) */
        r[2] = b*c/(a+b+c); /* C (Ω) */
        return 3;

    case 17: /* Star to delta */
        /* a = A (Ω), b = B (Ω), c = C (Ω) */
        r[0] = a+b+a*b/c; /* AB (Ω) */
        r[1] = b+c+b*c/a; /* BC (Ω) */
        r[2] = c+a+c*a/b; /* CA (Ω) */
        return 3;

    case 18: /* Conductor resistance */
        /* a = Resistivity (Ω·mm²/m), b = Length (m), c = Area (mm²) */
        r[0] = a*b/c; /* Resistance (Ω) */
        return 1;

    case 19: /* DC cable loss */
        /* a = Current (A), b = One-way length (m), c = Resistance (Ω/km) */
        r[0] = 2*a*b*c/1000; /* Round trip drop (V) */
        r[1] = 2*a*a*b*c/1000; /* Loss (W) */
        return 2;

    case 20: /* Charge flow */
        /* a = Current (A), b = Duration (s) */
        r[0] = a*b; /* Charge (C) */
        r[1] = a*b/3600; /* Capacity (Ah) */
        return 2;

    case 21: /* Capacitor bank */
        /* a = C₁ (µF), b = C₂ (µF) */
        r[0] = a*b/(a+b); /* Series (µF) */
        r[1] = a+b; /* Parallel (µF) */
        return 2;

    case 22: /* Inductor bank */
        /* a = L₁ (mH), b = L₂ (mH) */
        r[0] = a+b; /* Series (mH) */
        r[1] = a*b/(a+b); /* Parallel (mH) */
        return 2;

    case 23: /* Capacitor energy */
        /* a = Capacitance (µF), b = Voltage (V) */
        r[0] = a*b*b/2000; /* Energy (mJ) */
        r[1] = a*b; /* Charge (µC) */
        return 2;

    case 24: /* Inductor energy */
        /* a = Inductance (mH), b = Current (A) */
        r[0] = a*b*b/2; /* Energy (mJ) */
        return 1;

    case 25: /* Capacitor ramp */
        /* a = Current (mA), b = Time (ms), c = Capacitance (µF) */
        r[0] = a*b/c; /* Voltage change (V) */
        return 1;

    case 26: /* Inductor ramp */
        /* a = Voltage (V), b = Time (µs), c = Inductance (µH) */
        r[0] = a*b/c; /* Current change (A) */
        return 1;

    case 27: /* RL transient */
        /* a = Resistance (Ω), b = Inductance (mH), c = Supply (V), d = Time (ms) */
        r[0] = b/a; /* Time constant (ms) */
        r[1] = c/a*(1-exp(-d*a/b)); /* Current (A) */
        return 2;

    case 28: /* Plate capacitor */
        /* a = Area (cm²), b = Gap (mm), c = Relative permittivity */
        r[0] = 0.88541878*a*c/b; /* Capacitance (pF) */
        return 1;

    case 29: /* Inductive reactance */
        /* a = Frequency (Hz), b = Inductance (mH) */
        r[0] = 2*pi*a*b/1000; /* Reactance (Ω) */
        return 1;

    case 30: /* Capacitive reactance */
        /* a = Frequency (Hz), b = Capacitance (µF) */
        r[0] = 1e6/(2*pi*a*b); /* Magnitude (Ω) */
        return 1;

    case 31: /* Series RLC */
        /* a = Frequency (Hz), b = R (Ω), c = L (mH), d = C (µF) */
        r[0] = 2*pi*a*c/1000-1e6/(2*pi*a*d); /* Net reactance (Ω) */
        r[1] = sqrt(pow(b, 2)+pow(2*pi*a*c/1000-1e6/(2*pi*a*d), 2)); /* Impedance (Ω) */
        r[2] = atan((2*pi*a*c/1000-1e6/(2*pi*a*d))/b)*180/pi; /* Phase (°) */
        return 3;

    case 32: /* LC resonance */
        /* a = L (mH), b = C (µF) */
        r[0] = 1/(2*pi*sqrt(a*b*1e-9)); /* Resonance (Hz) */
        return 1;

    case 33: /* Series quality factor */
        /* a = L (mH), b = C (µF), c = Resistance (Ω) */
        r[0] = sqrt(1000*a/b)/c; /* Q */
        r[1] = 1000*c/(2*pi*a); /* Bandwidth (Hz) */
        return 2;

    case 34: /* Sine RMS */
        /* a = Peak (V), b = Offset (V) */
        r[0] = sqrt(a*a/2+b*b); /* Total RMS (V) */
        r[1] = 2*a; /* Peak-to-peak (V) */
        return 2;

    case 35: /* Power triangle */
        /* a = Real (kW), b = Reactive (kvar) */
        r[0] = sqrt(a*a+b*b); /* Apparent (kVA) */
        r[1] = a/sqrt(a*a+b*b); /* Power factor */
        r[2] = atan(b/a)*180/pi; /* Angle (°) */
        return 3;

    case 36: /* Power factor correction */
        /* a = Real (kW), b = Initial PF, c = Target PF */
        r[0] = a*(sqrt(1/pow(b, 2)-1)-sqrt(1/pow(c, 2)-1)); /* Compensation (kvar) */
        return 1;

    case 37: /* Three-phase power */
        /* a = Line voltage (V), b = Line current (A), c = Power factor */
        r[0] = sqrt(3)*a*b*c/1000; /* Real (kW) */
        r[1] = sqrt(3)*a*b/1000; /* Apparent (kVA) */
        return 2;

    case 38: /* Star and delta */
        /* a = Line voltage (V), b = Line current (A) */
        r[0] = a/sqrt(3); /* Star phase voltage (V) */
        r[1] = b/sqrt(3); /* Delta phase current (A) */
        return 2;

    case 39: /* Transformer ratio */
        /* a = Primary turns, b = Secondary turns, c = Primary (V), d = Secondary current (A) */
        r[0] = c*b/a; /* Secondary (V) */
        r[1] = d*b/a; /* Primary current (A) */
        return 2;

    case 40: /* Transformer EMF */
        /* a = Frequency (Hz), b = Turns, c = Peak flux (mWb) */
        r[0] = 4.44288*a*b*c/1000; /* Induced RMS (V) */
        return 1;

    case 41: /* Synchronous speed */
        /* a = Frequency (Hz), b = Pole pairs */
        r[0] = 60*a/b; /* Speed (rpm) */
        return 1;

    case 42: /* Induction motor slip */
        /* a = Synchronous (rpm), b = Rotor (rpm), c = Supply (Hz) */
        r[0] = 100*(a-b)/a; /* Slip (%) */
        r[1] = c*fabs(a-b)/a; /* Rotor frequency (Hz) */
        return 2;

    case 43: /* Shaft torque */
        /* a = Mechanical power (kW), b = Speed (rpm) */
        r[0] = 30000*a/(pi*b); /* Torque (N·m) */
        return 1;

    case 44: /* Motor efficiency */
        /* a = Shaft power (kW), b = Efficiency (%) */
        r[0] = 100*a/b; /* Input (kW) */
        r[1] = 100*a/b-a; /* Loss (kW) */
        return 2;

    case 45: /* DC motor back EMF */
        /* a = Terminal (V), b = Armature current (A), c = Armature (Ω) */
        r[0] = a-b*c; /* Back EMF (V) */
        r[1] = b*b*c; /* Copper loss (W) */
        return 2;

    case 46: /* Magnetic flux */
        /* a = Flux density (T), b = Area (cm²) */
        r[0] = a*b/10; /* Flux (mWb) */
        return 1;

    case 47: /* Solenoid field */
        /* a = Turns, b = Current (A), c = Length (cm) */
        r[0] = 4*pi*1e-2*a*b/c; /* Field (mT) */
        return 1;

    case 48: /* Mutual inductance */
        /* a = L₁ (mH), b = L₂ (mH), c = Coupling */
        r[0] = c*sqrt(a*b); /* Mutual (mH) */
        return 1;

    case 49: /* Buck converter */
        /* a = Input (V), b = Duty (%) */
        r[0] = a*b/100; /* Output (V) */
        return 1;

    case 50: /* Boost converter */
        /* a = Input (V), b = Duty (%) */
        r[0] = a/(1-b/100); /* Output (V) */
        return 1;

    case 51: /* Inverting buck-boost */
        /* a = Input (V), b = Duty (%) */
        r[0] = -a*b/(100-b); /* Output (V) */
        return 1;

    case 52: /* Buck ripple */
        /* a = Input (V), b = Duty (%), c = L (µH), d = Switching (kHz) */
        r[0] = a*(1-b/100)*b*10/(c*d); /* Ripple (A) */
        return 1;

    case 53: /* Linear regulator */
        /* a = Input (V), b = Output (V), c = Load (A) */
        if (a <= b) return -2;
        r[0] = (a-b)*c; /* Dissipation (W) */
        r[1] = 100*b/a; /* Efficiency (%) */
        return 2;

    case 54: /* Bridge rectifier */
        /* a = AC RMS (V), b = Diode drop (V) */
        r[0] = fmax(0, sqrt(2)*a-2*b); /* Peak after bridge (V) */
        return 1;

    case 55: /* Rectifier ripple */
        /* a = Load (A), b = Mains (Hz), c = Capacitor (µF) */
        r[0] = 1e6*a/(2*b*c); /* Ripple (V) */
        return 1;

    case 56: /* Half-wave rectifier */
        /* a = Source RMS (V), b = Load (Ω) */
        r[0] = sqrt(2)*a/pi; /* Average (V) */
        r[1] = a/sqrt(2); /* RMS (V) */
        r[2] = a*a/(2*b); /* Power (W) */
        return 3;

    case 57: /* MOSFET losses */
        /* a = RMS current (A), b = On resistance (mΩ), c = Bus (V), d = Switch current (A), e = Transition sum (ns), f = Frequency (kHz) */
        r[0] = a*a*b/1000; /* Conduction (W) */
        r[1] = c*d*e*f/2e6; /* Switching (W) */
        return 2;

    case 58: /* Gate drive */
        /* a = Gate charge (nC), b = Drive (V), c = Frequency (kHz) */
        r[0] = a*c/1000; /* Mean current (mA) */
        r[1] = a*b*c/1e6; /* Power (W) */
        return 2;

    case 59: /* LED resistor */
        /* a = Supply (V), b = Forward drop (V), c = Target (mA) */
        if (a <= b) return -2;
        r[0] = 1000*(a-b)/c; /* Resistance (Ω) */
        r[1] = (a-b)*c; /* Dissipation (mW) */
        return 2;

    case 60: /* BJT bias */
        /* a = Base (µA), b = Current gain */
        r[0] = a*b/1000; /* Collector (mA) */
        r[1] = a*(b+1)/1000; /* Emitter (mA) */
        return 2;

    case 61: /* Transconductance */
        /* a = Collector (mA), b = Thermal voltage (mV) */
        r[0] = 1000*a/b; /* gm (mS) */
        r[1] = b/a; /* Intrinsic resistance (Ω) */
        return 2;

    case 62: /* Inverting amplifier */
        /* a = Input (kΩ), b = Feedback (kΩ), c = Signal (V) */
        r[0] = -b/a; /* Gain */
        r[1] = -c*b/a; /* Output (V) */
        return 2;

    case 63: /* Non-inverting amplifier */
        /* a = To ground (kΩ), b = Feedback (kΩ), c = Signal (V) */
        r[0] = 1+b/a; /* Gain */
        r[1] = c*(1+b/a); /* Output (V) */
        return 2;

    case 64: /* Op-amp bandwidth */
        /* a = Gain bandwidth (MHz), b = Noise gain */
        r[0] = 1000*a/b; /* Bandwidth (kHz) */
        return 1;

    case 65: /* Slew rate */
        /* a = Peak (V), b = Frequency (kHz) */
        r[0] = 2*pi*a*b/1000; /* Minimum slew (V/µs) */
        return 1;

    case 66: /* 555 astable */
        /* a = R₁ (kΩ), b = R₂ (kΩ), c = C (nF) */
        r[0] = 1e6/(log(2)*(a+2*b)*c); /* Frequency (Hz) */
        r[1] = 100*(a+b)/(a+2*b); /* Duty (%) */
        return 2;

    case 67: /* 555 monostable */
        /* a = Resistance (kΩ), b = Capacitance (µF) */
        r[0] = log(3)*a*b; /* Pulse (ms) */
        return 1;

    case 68: /* Thermal noise */
        /* a = Resistance (Ω), b = Temperature (K), c = Bandwidth (Hz) */
        r[0] = 1e6*sqrt(4*1.380649e-23*a*b*c); /* RMS noise (µV) */
        return 1;

    case 69: /* ADC quantization */
        /* a = Reference (V), b = Bits, c = Input (V) */
        r[0] = 1000*a/pow(2, b); /* Step (mV) */
        r[1] = fmin(floor(c/a*pow(2, b)), pow(2, b)-1); /* Code */
        return 2;

    case 70: /* DAC output */
        /* a = Reference (V), b = Bits, c = Code */
        if (c >= pow(2,b)) return -4;
        r[0] = a*c/pow(2, b); /* Output (V) */
        r[1] = 1000*a/pow(2, b); /* Step (mV) */
        return 2;

    case 71: /* Clock period */
        /* a = Clock (MHz), b = Cycles */
        r[0] = 1000/a; /* Cycle (ns) */
        r[1] = b/a; /* Duration (µs) */
        return 2;

    case 72: /* Timer overflow */
        /* a = Clock (MHz), b = Prescaler, c = Bits */
        r[0] = b*pow(2, c)/(1000*a); /* Overflow (ms) */
        r[1] = 1e6*a/(b*pow(2, c)); /* Rate (Hz) */
        return 2;

    case 73: /* PWM timing */
        /* a = Frequency (kHz), b = Duty (%) */
        r[0] = 10*b/a; /* High (µs) */
        r[1] = 10*(100-b)/a; /* Low (µs) */
        return 2;

    case 74: /* UART throughput */
        /* a = Baud, b = Data bits, c = Parity bits, d = Stop bits */
        r[0] = a/(1+b+c+d); /* Frames/s */
        r[1] = a*b/(1+b+c+d); /* Payload (bit/s) */
        return 2;

    case 75: /* I²C rise time */
        /* a = Pull-up (kΩ), b = Bus (pF) */
        r[0] = 0.8473*a*b; /* Rise (ns) */
        return 1;

    case 76: /* Memory capacity */
        /* a = Address bits, b = Word bits */
        r[0] = pow(2, a); /* Words */
        r[1] = pow(2, a)*b/8192; /* Storage (KiB) */
        return 2;

    case 77: /* CMOS switching */
        /* a = Activity, b = Load (pF), c = Supply (V), d = Clock (MHz) */
        r[0] = a*b*c*c*d/1000; /* Dynamic power (mW) */
        return 1;

    case 78: /* Sampling limit */
        /* a = Highest tone (Hz), b = Sampling (Hz) */
        r[0] = b/2; /* Nyquist frequency (Hz) */
        r[1] = b/2-a; /* Margin (Hz) */
        return 2;

    case 79: /* FFT bins */
        /* a = Sampling (Hz), b = Samples */
        r[0] = a/b; /* Spacing (Hz) */
        r[1] = 1000*b/a; /* Window (ms) */
        return 2;

    case 80: /* Aliased tone */
        /* a = Tone (Hz), b = Sampling (Hz) */
        r[0] = fabs(a-b*round(a/b)); /* Observed (Hz) */
        return 1;

    case 81: /* Phase delay */
        /* a = Frequency (Hz), b = Delay (µs) */
        r[0] = 360*a*b/1e6; /* Phase lag (°) */
        return 1;

    case 82: /* Signal to noise */
        /* a = Signal (mW), b = Noise (mW) */
        r[0] = 10*log10(a/b); /* SNR (dB) */
        return 1;

    case 83: /* Harmonic distortion */
        /* a = Fundamental (V), b = Second (V), c = Third (V) */
        r[0] = 100*sqrt(b*b+c*c)/a; /* THD (%) */
        return 1;

    case 84: /* Band-pass bandwidth */
        /* a = Lower (Hz), b = Upper (Hz) */
        if (a >= b) return -3;
        r[0] = sqrt(a*b); /* Centre (Hz) */
        r[1] = b-a; /* Bandwidth (Hz) */
        r[2] = sqrt(a*b)/(b-a); /* Q */
        return 3;

    case 85: /* ADC ideal SNR */
        /* a = Resolution (bits) */
        r[0] = 6.0206*a+1.7609; /* SNR (dB) */
        return 1;

    case 86: /* Moving average */
        /* a = Samples, b = Sampling (Hz) */
        r[0] = b/a; /* First null (Hz) */
        r[1] = 500*(a-1)/b; /* Group delay (ms) */
        return 2;

    case 87: /* First-order response */
        /* a = Time constant (s), b = Time (s), c = Final value */
        r[0] = c*(1-exp(-b/a)); /* Response */
        r[1] = a*log(20); /* 95% time (s) */
        return 2;

    case 88: /* Damping ratio */
        /* a = Overshoot (%) */
        r[0] = -log(a/100)/sqrt(pi*pi+pow(log(a/100), 2)); /* Damping */
        return 1;

    case 89: /* Second-order response */
        /* a = Damping, b = Natural frequency (rad/s) */
        r[0] = 100*exp(-pi*a/sqrt(1-a*a)); /* Overshoot (%) */
        r[1] = pi/(b*sqrt(1-a*a)); /* Peak time (s) */
        r[2] = 4/(a*b); /* Settling estimate (s) */
        return 3;

    case 90: /* Feedback gain */
        /* a = Forward gain, b = Feedback factor */
        r[0] = a/(1+a*b); /* Closed loop */
        r[1] = 1/(1+a*b); /* Sensitivity */
        return 2;

    case 91: /* Integrator */
        /* a = Input (V), b = Duration (ms), c = R (kΩ), d = C (µF) */
        r[0] = -a*b/(c*d); /* Output change (V) */
        return 1;

    case 92: /* Pole time constant */
        /* a = Pole magnitude (rad/s) */
        r[0] = 1000/a; /* Time constant (ms) */
        r[1] = a/(2*pi); /* Corner (Hz) */
        return 2;

    case 93: /* Wavelength */
        /* a = Frequency (MHz), b = Velocity factor */
        r[0] = 299.792458*b/a; /* Wavelength (m) */
        r[1] = 299.792458*b/(4*a); /* Quarter wave (m) */
        return 2;

    case 94: /* Free-space path loss */
        /* a = Distance (km), b = Frequency (MHz) */
        r[0] = 20*log10(4*pi*a*b*1000/299.792458); /* Loss (dB) */
        return 1;

    case 95: /* RF link budget */
        /* a = Transmit (dBm), b = Tx gain (dBi), c = Rx gain (dBi), d = Path loss (dB), e = Other losses (dB) */
        r[0] = a+b+c-d-e; /* Received (dBm) */
        return 1;

    case 96: /* VSWR */
        /* a = Load (Ω), b = Line (Ω) */
        r[0] = fabs((a-b)/(a+b)); /* Reflection magnitude */
        r[1] = (1+fabs((a-b)/(a+b)))/(1-fabs((a-b)/(a+b))); /* VSWR */
        r[2] = 100*pow((a-b)/(a+b), 2); /* Reflected (%) */
        return 3;

    case 97: /* Shannon capacity */
        /* a = Bandwidth (kHz), b = SNR (dB) */
        r[0] = a*log(1+pow(10, b/10))/log(2); /* Capacity (kbit/s) */
        return 1;

    case 98: /* FM bandwidth */
        /* a = Deviation (kHz), b = Highest tone (kHz) */
        r[0] = 2*(a+b); /* Bandwidth (kHz) */
        r[1] = a/b; /* Modulation index */
        return 2;

    case 99: /* dBm to power */
        /* a = Level (dBm) */
        r[0] = pow(10, a/10); /* Power (mW) */
        r[1] = pow(10, (a-30)/10); /* Power (W) */
        return 2;

    case 100: /* Power to dBm */
        /* a = Power (W) */
        r[0] = 10*log10(a*1000); /* Level (dBm) */
        r[1] = 10*log10(a); /* Level (dBW) */
        return 2;

    case 101: /* Battery pack */
        /* a = Cell (V), b = Cell capacity (Ah), c = Series count, d = Parallel count */
        r[0] = a*c; /* Voltage (V) */
        r[1] = b*d; /* Capacity (Ah) */
        r[2] = a*b*c*d; /* Energy (Wh) */
        return 3;

    case 102: /* Battery runtime */
        /* a = Energy (Wh), b = Load (W), c = Usable (%), d = Efficiency (%) */
        r[0] = a*c*d/(10000*b); /* Runtime (h) */
        return 1;

    case 103: /* Battery C-rate */
        /* a = Capacity (Ah), b = Current (A) */
        r[0] = b/a; /* C-rate */
        r[1] = 60*a/b; /* Ideal time (min) */
        return 2;

    case 104: /* Solar yield */
        /* a = Array (kW), b = Peak sun hours, c = Performance (%) */
        r[0] = a*b*c/100; /* Daily (kWh) */
        r[1] = 30*a*b*c/100; /* 30 days (kWh) */
        return 2;

    case 105: /* EV range */
        /* a = Usable energy (kWh), b = Consumption (kWh/100km) */
        r[0] = 100*a/b; /* Distance (km) */
        return 1;

    case 106: /* Energy use */
        /* a = Power (W), b = Hours per day, c = Days */
        r[0] = a*b*c/1000; /* Total (kWh) */
        return 1;

    case 107: /* Wind turbine */
        /* a = Radius (m), b = Wind (m/s), c = Air density (kg/m³), d = Power coefficient */
        r[0] = 0.5*c*pi*a*a*pow(b, 3)*d; /* Shaft power (W) */
        return 1;

    case 108: /* NTC thermistor */
        /* a = Measured (Ω), b = Reference (Ω), c = Beta (K), d = Reference (°C) */
        if (1/(d+273.15)+log(a/b)/c <= 0) return -6;
        r[0] = 1/(1/(d+273.15)+log(a/b)/c)-273.15; /* Temperature (°C) */
        return 1;

    case 109: /* RTD linear model */
        /* a = Reading (Ω), b = At zero (Ω), c = Coefficient */
        r[0] = (a/b-1)/c; /* Temperature (°C) */
        return 1;

    case 110: /* Strain gauge */
        /* a = Change (Ω), b = Nominal (Ω), c = Gauge factor */
        r[0] = 1e6*a/(b*c); /* Strain (µε) */
        return 1;

    case 111: /* Current loop */
        /* a = Loop (mA), b = Lower range, c = Upper range */
        r[0] = b+(a-4)*(c-b)/16; /* Reading */
        r[1] = 100*(a-4)/16; /* Span (%) */
        return 2;

    case 112: /* Shunt measurement */
        /* a = Drop (mV), b = Shunt (mΩ) */
        r[0] = a/b; /* Current (A) */
        r[1] = a*a/(1000*b); /* Power (W) */
        return 2;

    case 113: /* Meter loading */
        /* a = Open circuit (V), b = Source (kΩ), c = Meter (MΩ) */
        r[0] = a*1000*c/(b+1000*c); /* Measured (V) */
        r[1] = 100*b/(b+1000*c); /* Error magnitude (%) */
        return 2;

    case 114: /* Oscilloscope rise time */
        /* a = Bandwidth (MHz) */
        r[0] = 350/a; /* Rise time (ns) */
        return 1;

    case 115: /* Measurement error */
        /* a = Measured, b = Reference */
        r[0] = fabs(a-b); /* Absolute error */
        r[1] = 100*fabs(a-b)/b; /* Relative error (%) */
        return 2;

    case 116: /* Encoder speed */
        /* a = Pulse count, b = Pulses per rev, c = Gate time (s) */
        r[0] = 60*a/(b*c); /* Speed (rpm) */
        return 1;

    case 117: /* Ultrasonic distance */
        /* a = Echo time (µs), b = Sound speed (m/s) */
        r[0] = a*b/20000; /* Distance (cm) */
        return 1;

    case 118: /* Sensor calibration */
        /* a = Raw reading, b = Raw zero, c = Raw span point, d = Full scale */
        if (b == c) return -5;
        r[0] = d*(a-b)/(c-b); /* Calibrated value */
        return 1;

    case 119: /* Thermal resistance */
        /* a = Loss (W), b = Ambient (°C), c = Thermal resistance (K/W) */
        r[0] = a*c; /* Rise (K) */
        r[1] = b+a*c; /* Junction (°C) */
        return 2;
    default: return -1;
    }
}
