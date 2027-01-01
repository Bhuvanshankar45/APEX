const http = require('http');
const fs = require('fs');
const path = require('path');

const PORT = 8080;

const WEATHER_PRESETS = {
  Clear:        { condition: 'Clear',        grip: 1.00, wetness: 0.00, rain: 0.0, snow: 0.0, fog: 0.005 },
  Fog:          { condition: 'Fog',          grip: 0.90, wetness: 0.25, rain: 0.0, snow: 0.0, fog: 0.085 },
  LightRain:    { condition: 'LightRain',    grip: 0.78, wetness: 0.75, rain: 0.45, snow: 0.0, fog: 0.030 },
  Thunderstorm: { condition: 'Thunderstorm', grip: 0.68, wetness: 1.00, rain: 1.0, snow: 0.0, fog: 0.055 },
  Snow:         { condition: 'Snow',         grip: 0.55, wetness: 0.40, rain: 0.0, snow: 0.85, fog: 0.045 },
};

const BIOMES = [
  'Modern City', 'Skyscraper District', 'Highways', 'Expressways',
  'Mountain Roads', 'Desert Roads', 'Beach Roads', 'Countryside',
  'Bridges & Tunnels', 'Industrial Areas', 'Apex GP Circuit',
  'Underground Street', 'Hidden Canyon'
];

const CHECKPOINTS = 8;
const TOTAL_LAPS = 3;

let state = {
  raceId: 'RACE_APEX_01',
  mode: 'CircuitRacing',
  phase: 'Racing',
  timeOfDayHours: 17.8,
  weather: WEATHER_PRESETS.Clear,
  elapsedSec: 0,
  events: [],
  players: [],
  antiCheatAlerts: 0,
};

function logEvent(type, detail) {
  const ts = new Date().toISOString().substr(11, 8);
  state.events.unshift({ ts, type, detail });
  if (state.events.length > 24) state.events.pop();
}

function initRace() {
  state.elapsedSec = 0;
  state.phase = 'Racing';
  state.players = [];
  for (let i = 0; i < 16; i++) {
    const angle = (i / 16) * Math.PI * 0.25;
    state.players.push({
      playerId: `player_${i}`,
      displayName: i === 0 ? 'YOU (Host)' : `Racer_${i < 10 ? '0' + i : i}`,
      vehicleId: ['ApexGT', 'ViperRS', 'HorizonX', 'TougeZ'][i % 4],
      angle: -angle * 0.4,
      radius: 180 + (i % 2 === 0 ? -12 : 12),
      speedKmh: 160 + Math.random() * 40,
      baseSkill: 0.86 + (15 - i) * 0.01 + Math.random() * 0.06,
      lap: 1,
      checkpoint: 0,
      progress: 0,
      rank: i + 1,
      nitro: i % 3 === 0,
      connected: true,
      sessionToken: `SESS_${i}_998877`,
      finished: false,
      finishTime: 0,
    });
  }
  state.events = [];
  logEvent('OnRaceStarted', `${state.mode} | 16/16 Players | ${TOTAL_LAPS} Laps`);
}

initRace();

// Authoritative 20Hz simulation tick
setInterval(() => {
  const dt = 0.05;
  state.timeOfDayHours = (state.timeOfDayHours + dt * 0.05) % 24;
  if (state.phase !== 'Racing') return;
  state.elapsedSec += dt;

  let finishedCount = 0;
  for (const p of state.players) {
    if (!p.connected) continue;
    if (p.finished) { finishedCount++; continue; }

    const targetSpeed = (240 + Math.sin(p.angle * 3) * 45) * p.baseSkill * (0.75 + 0.25 * state.weather.grip);
    p.speedKmh += (targetSpeed - p.speedKmh) * 0.12;
    p.nitro = Math.sin(p.angle * 2) > 0.75;
    const angularVel = (p.speedKmh / 3.6) / p.radius;
    p.angle += angularVel * dt;

    const totalAngle = p.angle;
    const newLap = Math.min(TOTAL_LAPS, Math.floor(totalAngle / (Math.PI * 2)) + 1);
    const lapFrac = ((totalAngle % (Math.PI * 2)) + Math.PI * 2) % (Math.PI * 2) / (Math.PI * 2);
    const newCp = Math.floor(lapFrac * CHECKPOINTS);

    if (newCp !== p.checkpoint || newLap !== p.lap) {
      if (newLap > p.lap && p.lap >= TOTAL_LAPS) {
        p.finished = true;
        p.finishTime = Number(state.elapsedSec.toFixed(2));
        finishedCount++;
        logEvent('OnCheckpointReached', `${p.displayName} crossed FINISH (${p.finishTime}s)`);
      } else if (newCp !== p.checkpoint) {
        logEvent('OnCheckpointReached', `${p.displayName} CP ${newCp + 1}/${CHECKPOINTS} (Lap ${newLap})`);
      }
      p.lap = newLap;
      p.checkpoint = newCp;
    }
    p.progress = p.finished ? 1000 - p.finishTime : totalAngle;
  }

  const sorted = [...state.players].sort((a, b) => b.progress - a.progress);
  sorted.forEach((p, idx) => { p.rank = idx + 1; });

  if (finishedCount >= state.players.filter(x => x.connected).length) {
    state.phase = 'Finished';
    const winner = sorted[0];
    logEvent('OnRaceFinished', `Winner: ${winner.displayName} (${winner.finishTime}s) | Server Validated`);
  }
}, 50);

const server = http.createServer((req, res) => {
  if (req.url === '/api/state' && req.method === 'GET') {
    res.writeHead(200, { 'Content-Type': 'application/json' });
    res.end(JSON.stringify({ ...state, biomes: BIOMES }));
    return;
  }

  if (req.url === '/api/action' && req.method === 'POST') {
    let body = '';
    req.on('data', chunk => body += chunk);
    req.on('end', () => {
      try {
        const data = JSON.parse(body || '{}');
        if (data.type === 'restart') initRace();
        else if (data.type === 'weather' && WEATHER_PRESETS[data.value]) {
          state.weather = WEATHER_PRESETS[data.value];
          logEvent('WeatherSystem', `Weather -> ${data.value} (Grip: ${state.weather.grip})`);
        } else if (data.type === 'time') {
          state.timeOfDayHours = Number(data.value) || 12;
          logEvent('Environment', `Time of day set to ${state.timeOfDayHours.toFixed(1)}h`);
        } else if (data.type === 'anticheat') {
          state.antiCheatAlerts++;
          logEvent('AntiCheat', `REJECTED 920 km/h speedhack from Racer_05 -> Clamped & Flagged (#${state.antiCheatAlerts})`);
        } else if (data.type === 'reconnect') {
          const p = state.players[3];
          if (p) {
            p.connected = !p.connected;
            logEvent(p.connected ? 'OnPlayerJoinedRace' : 'OnPlayerLeftRace',
              p.connected ? `${p.displayName} reconnected via ${p.sessionToken}` : `${p.displayName} disconnected (45s grace window)`);
          }
        }
      } catch (_) {}
      res.writeHead(200, { 'Content-Type': 'application/json' });
      res.end(JSON.stringify({ ok: true }));
    });
    return;
  }

  const filePath = path.join(__dirname, 'index.html');
  fs.readFile(filePath, (err, content) => {
    if (err) {
      res.writeHead(500);
      res.end('Error loading index.html');
      return;
    }
    res.writeHead(200, { 'Content-Type': 'text/html' });
    res.end(content);
  });
});

server.listen(PORT, '127.0.0.1', () => {
  console.log(`Apex Horizon Localhost Dashboard running at http://localhost:${PORT}`);
});
