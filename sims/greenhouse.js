// GreenhouseAutomation.ino: fan 30/27 °C, water below 35% until 55%, 30 s runs with 5 min rests.
import { approach, clamp } from '../kit.js';
const FAN_ON_C = 30, FAN_OFF_C = 27, WATER_BELOW = 35, WATER_UNTIL = 55, PUMP_MAX_RUN_MS = 30000, PUMP_REST_MS = 300000, SAMPLE_MS = 2000;

export default {
  speed: 60,
  note: 'Time runs 60 times faster here: one second is one minute in the greenhouse.',
  controls: [
    { type: 'range', id: 'outside', label: 'Temperature outside', min: 5, max: 42, value: 26, unit: '°C' },
    { type: 'range', id: 'sun', label: 'Sunshine', min: 0, max: 100, step: 5, value: 60, unit: '%' },
    { type: 'switch', id: 'probe', label: 'Soil probe connected', value: true },
    { type: 'switch', id: 'dht', label: 'Temperature sensor connected', value: true },
  ],
  create: () => ({
    air: 27, wet: 41, temperature: NaN, humidity: NaN, soil: NaN, nextSample: 0,
    fan: { mode: 'auto', on: false }, pump: { mode: 'auto', on: false }, light: { mode: 'off', on: false },
    startedAt: 0, stoppedAt: 0, rested: true,
  }),
  step(s, c, dt, now) {
    // The greenhouse: sun heats it, the fan brings in outside air, warm plants drink.
    s.air = approach(s.air, c.outside + c.sun * (s.fan.on ? 0.03 : 0.14), s.fan.on ? 1 / 240 : 1 / 900, dt);
    s.wet = clamp(s.wet - dt * (0.0025 + Math.max(0, s.air - 15) * 0.00022) + (s.pump.on ? dt * 0.55 : 0), 0, 100);
    if (now >= s.nextSample) {
      s.nextSample = now + SAMPLE_MS;
      s.temperature = c.dht ? s.air : NaN;
      s.humidity = c.dht ? clamp(78 - (s.air - 18) * 1.6 + s.wet * 0.1, 20, 98) : NaN;
      s.soil = c.probe ? s.wet : NaN;
    }
    if (s.fan.mode !== 'auto') s.fan.on = s.fan.mode === 'on';
    else if (s.temperature >= FAN_ON_C) s.fan.on = true;
    else if (s.temperature <= FAN_OFF_C) s.fan.on = false;
    runPump(s, now);
    s.light.on = s.light.mode === 'on';
  },
  get: {
    '/api/state': (s) => ({ temperature: s.temperature, humidity: s.humidity, soil: s.soil, fan: s.fan, pump: s.pump, light: s.light }),
  },
  post: {
    '/api/device': (s, c, { name, mode }) => {
      if (!['fan', 'pump', 'light'].includes(name) || !['on', 'off', 'auto'].includes(mode) || (name === 'light' && mode === 'auto'))
        return [400, 'That device or mode does not exist.'];
      s[name].mode = mode;
      return 'Saved.';
    },
  },
  outputs: (s) => [['Fan relay', s.fan.on], ['Pump relay', s.pump.on], ['Light relay', s.light.on]],
};

function runPump(s, now) {
  if (!s.rested && now - s.stoppedAt >= PUMP_REST_MS) s.rested = true;
  let on = s.pump.on;
  if (s.pump.mode !== 'auto') on = s.pump.mode === 'on';
  else if (Number.isNaN(s.soil) || s.soil >= WATER_UNTIL) on = false;
  else if (s.soil < WATER_BELOW) on = s.pump.on || s.rested;
  if (s.pump.on && now - s.startedAt >= PUMP_MAX_RUN_MS) {
    on = false;
    if (s.pump.mode === 'on') s.pump.mode = 'off';
  }
  if (on && !s.pump.on) s.startedAt = now;
  if (!on && s.pump.on) { s.stoppedAt = now; s.rested = false; }
  s.pump.on = on;
}
