
#include <Arduino.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WebServer.h>
#include <cstring>
#include <cstdlib>
#include <time.h>
#include <sys/time.h>

// =====================================================
// 1. CONFIGURACOES
// =====================================================

// MAX6675
const uint8_t PIN_SCK = 12;
const uint8_t PIN_CS  = 14;
const uint8_t PIN_SO  = 13;

// Controles fisicos
const uint8_t PIN_BOTAO = 4;  // Botao entre GPIO 4 e GND
const uint8_t PIN_LED   = 5;  // LED de status (verde)
const uint8_t PIN_LED_ALERTA = 6;  // LED de alerta (vermelho)
const float LIMIAR_TEMPERATURA_ALERTA = 900.00;  // graus Celsius

// Aquisicao
const uint8_t NUM_AMOSTRAS = 5;
const uint32_t INTERVALO_AMOSTRAS = 250;
const uint32_t INTERVALO_PONTOS = 20000;
const uint32_t DURACAO_MAXIMA_SESSAO_MS = 5UL *  60UL * 60UL * 1000UL; // 5 horas

// Reserva de memoria
const size_t RESERVA_MEMORIA = 1024;

// Rede Wi-Fi propria da ESP32-S3 (Access Point)
const char *NOME_REDE = "NOME_REDE";
const char *SENHA_REDE = "SUA_SENHA_AQUI"; // minimo de 8 caracteres

// Endereco da pagina web
IPAddress enderecoIP(192, 168, 4, 1);
IPAddress gateway(192, 168, 4, 1);
IPAddress mascara(255, 255, 255, 0);

WebServer servidor(80);
bool servidorIniciado = false;

// Pagina provisoria para testar a conexao e o servidor web.
const char PAGINA_INICIAL[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#314528">
  <title>DataLogger - Tratamento</title>
  <style>
    * { box-sizing: border-box; }
    body { font-family: Arial, sans-serif; margin: 0; padding: 24px 16px; background: #f3f5f2; color: #263326; }
    main { max-width: 760px; margin: 18px auto; }
    header { margin-bottom: 20px; }
    h1 { margin: 0 0 6px; color: #314528; font-size: 1.8rem; }
    .subtitle { margin: 0; color: #657064; }
    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(210px, 1fr)); gap: 14px; }
    .card { background: white; border-radius: 14px; padding: 20px; box-shadow: 0 3px 18px #0000000c; }
    .label { color: #687467; font-size: .9rem; margin-bottom: 10px; }
    .value { color: #314528; font-size: 1.55rem; font-weight: 700; overflow-wrap: anywhere; }
    .temperature { font-size: 2.8rem; }
    .unit { font-size: 1.1rem; font-weight: 500; }
    .status { display: inline-block; padding: 7px 11px; border-radius: 20px; background: #e9eee7; color: #314528; font-weight: 700; font-size: .9rem; }
    .status.active { background: #e5f3e5; color: #23612a; }
    .status.error { background: #fbe8e6; color: #9b2c25; }
    .controls { margin-top: 14px; display: flex; flex-wrap: wrap; gap: 10px; }
    button { border: 0; border-radius: 10px; padding: 12px 18px; font-size: 1rem; font-weight: 700; cursor: pointer; }
    button:disabled { opacity: .45; cursor: not-allowed; }
    #startButton { background: #314528; color: white; }
    #finishButton { background: #a33b32; color: white; }
    #controlMessage { min-height: 1.2em; margin-top: 10px; color: #687467; font-size: .9rem; }
    .sessions { margin-top: 14px; }
    .session-row { display: flex; justify-content: space-between; align-items: center; gap: 12px; padding: 13px 0; border-bottom: 1px solid #edf0eb; }
    .session-row:last-child { border-bottom: 0; }
    .session-info { min-width: 0; }
    .session-name { font-weight: 700; color: #314528; }
    .session-meta { margin-top: 4px; color: #687467; font-size: .85rem; overflow-wrap: anywhere; }
    .session-status { display: inline-block; margin-top: 5px; padding: 4px 8px; border-radius: 12px; background: #e9eee7; color: #314528; font-size: .78rem; font-weight: 700; }
    .download-link { display: inline-block; flex: 0 0 auto; padding: 9px 12px; border-radius: 8px; background: #314528; color: white; text-decoration: none; font-weight: 700; font-size: .9rem; }
    .secondary-button { background: #e9eee7; color: #314528; }
    .chart-card { margin-top: 14px; }
    .chart-heading { display:flex; justify-content:space-between; align-items:center; gap:10px; flex-wrap:wrap; }
    .chart-title { color:#314528; font-weight:700; }
    #chartInfo { color:#687467; font-size:.85rem; margin-top:8px; }
    .chart-wrap { position:relative; width:100%; height:320px; margin-top:12px; }
    #temperatureChart { display:block; width:100%; height:100%; }
    .stats-grid { margin-top: 12px; }
    .stat-card { background: white; border-radius: 12px; padding: 15px 18px; box-shadow: 0 3px 18px #0000000c; }
    .stat-value { color: #314528; font-size: 1.35rem; font-weight: 700; }
    .chart-button { border:0; border-radius:8px; padding:8px 11px; background:#e9eee7; color:#314528; font-weight:700; cursor:pointer; }
    .chart-button.selected { background:#314528; color:white; }
    .foot { margin-top: 16px; color: #687467; font-size: .85rem; text-align: center; }
    #connection { margin-top: 14px; font-size: .9rem; color: #687467; }
  </style>
</head>
<body>
  <main>
    <header>
      <h1>DataLogger - Tratamento</h1>
      <p class="subtitle">Monitoramento do sistema de aquisicao termica</p>
    </header>
    <section class="grid">
      <article class="card">
        <div class="label">Ultima leitura do termopar</div>
        <div class="value temperature" id="temperature">-- <span class="unit">C</span></div>
        <div class="label" id="thermocouple">Aguardando primeira leitura</div>
      </article>
      <article class="card">
        <div class="label">Estado do sistema</div>
        <div><span class="status" id="state">Inicializando</span></div>
        <div class="label" style="margin-top:12px">Sessao atual: <strong id="session">--</strong></div>
      </article>
      <article class="card">
        <div class="label">Pontos registrados</div>
        <div class="value" id="points">0</div>
        <div class="label">Pontos validos: <strong id="validPoints">0</strong></div>
      </article>
      <article class="card">
        <div class="label">Dispositivos conectados</div>
        <div class="value" id="clients">0</div>
        <div class="label">Memoria livre: <strong id="storage">--</strong></div>
      </article>
    </section>
    <section class="card" style="margin-top:14px">
      <div class="label">Controle do experimento</div>
      <div class="controls">
        <button id="startButton" onclick="sendCommand('/api/start')">Iniciar experimento</button>
        <button id="finishButton" onclick="confirmFinish()">Finalizar experimento</button>
      </div>
      <div id="controlMessage">Os comandos também continuam disponíveis pelo Monitor Serial.</div>
      <div class="label" id="clockStatus" style="margin-top:8px">Relogio: aguardando sincronizacao pelo navegador.</div>
      <div class="label">Duracao maxima automatica de cada sessao: 05:00:00.</div>
    </section>
    <section class="card chart-card">
      <div class="chart-heading">
        <div>
          <div class="chart-title">Temperatura em função do tempo</div>
          <div class="label" id="chartSession" style="margin:5px 0 0">Aguardando sessão</div>
        </div>
        <button class="secondary-button" onclick="loadGraph(selectedSession)">Atualizar gráfico</button>
      </div>
      <div class="chart-wrap"><canvas id="temperatureChart"></canvas></div>
      <div id="chartInfo">O gráfico será atualizado automaticamente durante a aquisição.</div>
    </section>
    <section class="grid stats-grid">
      <article class="stat-card"><div class="label">Temperatura mínima</div><div class="stat-value" id="statMin">--</div></article>
      <article class="stat-card"><div class="label">Temperatura máxima</div><div class="stat-value" id="statMax">--</div></article>
      <article class="stat-card"><div class="label">Temperatura média</div><div class="stat-value" id="statAvg">--</div></article>
      <article class="stat-card"><div class="label">Duração registrada</div><div class="stat-value" id="statDuration">--</div></article>
    </section>
    <section class="card sessions">
      <div style="display:flex;justify-content:space-between;align-items:center;gap:10px;flex-wrap:wrap">
        <div class="label" style="margin:0">Sessões armazenadas</div>
        <button class="secondary-button" id="refreshSessions" onclick="loadSessions()">Atualizar lista</button>
      </div>
      <div id="sessionsList" style="margin-top:10px">Carregando sessões...</div>
    </section>
    <div id="connection">Conectando ao sistema...</div>
    <p class="foot">Atualizacao automatica a cada segundo. Os dados sao atualizados automaticamente; os botoes permitem controlar a aquisicao pela rede local.</p>
  </main>
  <script>
    const el = id => document.getElementById(id);
    let selectedSession = 0;
    let lastLiveSession = 0;
    let graphPoints = [];
    function stateLabel(state) {
      const labels = { IDLE: 'Aguardando inicio', ACQUIRING: 'Realizando leitura', WAITING: 'Aguardando proximo ponto', ERROR: 'Erro', FINISHED: 'Experimento finalizado' };
      return labels[state] || state;
    }
    async function loadSessions() {
      const list = el('sessionsList');
      const button = el('refreshSessions');
      button.disabled = true;
      try {
        const response = await fetch('/api/sessions', { cache: 'no-store' });
        if (!response.ok) throw new Error('Resposta HTTP ' + response.status);
        const data = await response.json();
        list.replaceChildren();
        if (!data.sessions || data.sessions.length === 0) {
          list.textContent = 'Nenhuma sessão encontrada.';
          return;
        }
        data.sessions.sort((a, b) => b.session - a.session);
        data.sessions.forEach(session => {
          const row = document.createElement('div');
          row.className = 'session-row';
          const info = document.createElement('div');
          info.className = 'session-info';
          const name = document.createElement('div');
          name.className = 'session-name';
          name.textContent = 'Sessão ' + session.session + (session.datetime ? ' • ' + session.datetime : '');
          const meta = document.createElement('div');
          meta.className = 'session-meta';
          meta.textContent = session.filename + ' • ' + session.bytes + ' bytes';
          const status = document.createElement('span');
          status.className = 'session-status';
          status.textContent = session.status;
          info.append(name, meta, status);
          const link = document.createElement('a');
          link.className = 'download-link';
          link.href = '/api/download?session=' + encodeURIComponent(session.session);
          link.textContent = 'Baixar CSV';
          link.setAttribute('aria-label', 'Baixar CSV da sessão ' + session.session);
          const graphButton = document.createElement('button');
          graphButton.className = 'chart-button';
          graphButton.textContent = 'Ver gráfico';
          graphButton.onclick = () => {
            selectedSession = Number(session.session);
            loadGraph(selectedSession);
            document.querySelectorAll('.chart-button').forEach(button => button.classList.remove('selected'));
            graphButton.classList.add('selected');
          };
          const actions = document.createElement('div');
          actions.style.display = 'flex';
          actions.style.flexWrap = 'wrap';
          actions.style.gap = '7px';
          actions.append(graphButton, link);
          row.append(info, actions);
          list.append(row);
        });
      } catch (error) {
        list.textContent = 'Não foi possível carregar as sessões. Verifique a conexão com a ESP32-S3.';
      } finally {
        button.disabled = false;
      }
    }
    function formatDuration(seconds) {
      if (!Number.isFinite(seconds) || seconds < 0) return '--';
      const total = Math.floor(seconds);
      const hours = Math.floor(total / 3600);
      const minutes = Math.floor((total % 3600) / 60);
      const secs = total % 60;
      return [hours, minutes, secs].map(value => String(value).padStart(2, '0')).join(':');
    }

    function updateGraphStats(points) {
      const valid = points.filter(point => point.valid && Number.isFinite(point.temp));
      if (valid.length > 0) {
        const values = valid.map(point => point.temp);
        let minimum = Infinity;
        let maximum = -Infinity;
        let sum = 0;
        values.forEach(value => {
          if (value < minimum) minimum = value;
          if (value > maximum) maximum = value;
          sum += value;
        });
        const average = sum / values.length;
        el('statMin').textContent = minimum.toFixed(2) + ' °C';
        el('statMax').textContent = maximum.toFixed(2) + ' °C';
        el('statAvg').textContent = average.toFixed(2) + ' °C';
      } else {
        el('statMin').textContent = '--';
        el('statMax').textContent = '--';
        el('statAvg').textContent = '--';
      }
      const timed = points.filter(point => Number.isFinite(point.t));
      const duration = timed.length > 1 ? timed[timed.length - 1].t - timed[0].t : (timed.length === 1 ? timed[0].t : NaN);
      el('statDuration').textContent = Number.isFinite(duration) ? formatDuration(duration) : '--';
    }

    function drawGraph(points, session) {
      updateGraphStats(points);
      const canvas = el('temperatureChart');
      const rect = canvas.getBoundingClientRect();
      const dpr = window.devicePixelRatio || 1;
      const width = Math.max(320, rect.width);
      const height = Math.max(220, rect.height);
      canvas.width = Math.round(width * dpr);
      canvas.height = Math.round(height * dpr);
      const ctx = canvas.getContext('2d');
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
      ctx.clearRect(0, 0, width, height);

      const valid = points.filter(point => point.valid && Number.isFinite(point.temp));
      el('chartSession').textContent = session > 0 ? 'Sessão ' + session : 'Nenhuma sessão selecionada';
      if (valid.length === 0) {
        ctx.fillStyle = '#687467';
        ctx.font = '14px Arial';
        ctx.textAlign = 'center';
        ctx.fillText('Ainda não há pontos válidos para esta sessão.', width / 2, height / 2);
        el('chartInfo').textContent = points.length ? 'Foram registrados pontos, mas nenhum possui temperatura válida.' : 'Aguardando dados da sessão.';
        return;
      }

      const left = 62, right = 18, top = 18, bottom = 46;
      const plotW = width - left - right;
      const plotH = height - top - bottom;
      let minT = Infinity, maxT = -Infinity;
      let minY = Infinity, maxY = -Infinity;
      valid.forEach(point => {
        if (point.t < minT) minT = point.t;
        if (point.t > maxT) maxT = point.t;
        if (point.temp < minY) minY = point.temp;
        if (point.temp > maxY) maxY = point.temp;
      });
      if (maxY === minY) { minY -= 1; maxY += 1; }
      const yPad = (maxY - minY) * 0.12;
      minY -= yPad; maxY += yPad;
      const maxX = maxT === minT ? minT + 1 : maxT;
      const x = value => left + ((value - minT) / (maxX - minT)) * plotW;
      const y = value => top + (1 - (value - minY) / (maxY - minY)) * plotH;

      ctx.strokeStyle = '#e5e9e2'; ctx.lineWidth = 1;
      ctx.fillStyle = '#687467'; ctx.font = '11px Arial';
      ctx.textAlign = 'right'; ctx.textBaseline = 'middle';
      for (let i = 0; i <= 4; i++) {
        const value = minY + (maxY - minY) * i / 4;
        const yy = y(value);
        ctx.beginPath(); ctx.moveTo(left, yy); ctx.lineTo(width - right, yy); ctx.stroke();
        ctx.fillText(value.toFixed(1), left - 8, yy);
      }
      ctx.textAlign = 'center'; ctx.textBaseline = 'top';
      for (let i = 0; i <= 4; i++) {
        const value = minT + (maxX - minT) * i / 4;
        const xx = x(value);
        ctx.beginPath(); ctx.moveTo(xx, top); ctx.lineTo(xx, top + plotH); ctx.stroke();
        ctx.fillText(value.toFixed(0), xx, top + plotH + 7);
      }
      ctx.strokeStyle = '#314528'; ctx.lineWidth = 2;
      ctx.beginPath();
      let drawing = false;
      points.forEach(point => {
        if (!point.valid || !Number.isFinite(point.temp)) { drawing = false; return; }
        const px = x(point.t), py = y(point.temp);
        if (!drawing) { ctx.moveTo(px, py); drawing = true; }
        else ctx.lineTo(px, py);
      });
      ctx.stroke();
      ctx.fillStyle = '#314528';
      valid.forEach(point => {
        ctx.beginPath(); ctx.arc(x(point.t), y(point.temp), 3, 0, Math.PI * 2); ctx.fill();
      });
      ctx.fillStyle = '#263326'; ctx.font = '12px Arial';
      ctx.textAlign = 'center'; ctx.textBaseline = 'alphabetic';
      ctx.fillText('Tempo desde o início (s)', left + plotW / 2, height - 7);
      ctx.save(); ctx.translate(15, top + plotH / 2); ctx.rotate(-Math.PI / 2);
      ctx.fillText('Temperatura (°C)', 0, 0); ctx.restore();
      el('chartInfo').textContent = points.length + ' ponto(s) registrado(s), ' + valid.length + ' válido(s).';
    }

    async function loadGraph(session) {
      if (!session || session < 1) return;
      try {
        const response = await fetch('/api/series?session=' + encodeURIComponent(session), { cache: 'no-store' });
        if (!response.ok) throw new Error('HTTP ' + response.status);
        const data = await response.json();
        if (Number(session) !== selectedSession) return;
        graphPoints = data.points || [];
        drawGraph(graphPoints, Number(data.session));
      } catch (error) {
        el('chartInfo').textContent = 'Não foi possível carregar os dados do gráfico.';
      }
    }

    window.addEventListener('resize', () => drawGraph(graphPoints, selectedSession));

    async function updateStatus() {
      try {
        const response = await fetch('/api/status', { cache: 'no-store' });
        if (!response.ok) throw new Error('Resposta HTTP ' + response.status);
        const data = await response.json();
        if (!data.reading_available) {
          el('temperature').innerHTML = '-- <span class="unit">C</span>';
          el('thermocouple').textContent = 'Aguardando primeira leitura';
        } else if (data.thermocouple_ok) {
          el('temperature').innerHTML = Number(data.temperature).toFixed(2) + ' <span class="unit">C</span>';
          el('thermocouple').textContent = 'Ultima leitura valida';
        } else {
          el('temperature').textContent = 'Sem leitura';
          el('thermocouple').textContent = 'Verifique o termopar';
        }
        el('state').textContent = stateLabel(data.state);
        el('state').className = 'status' + (data.state === 'ACQUIRING' || data.state === 'WAITING' ? ' active' : '') + (data.state === 'ERROR' ? ' error' : '');
        el('session').textContent = data.session > 0 ? data.session : '--';
        el('points').textContent = data.points;
        el('validPoints').textContent = data.valid_points;
        el('clients').textContent = data.clients;
        el('storage').textContent = (data.storage_free / 1024).toFixed(1) + ' kB';
        const running = data.state === 'ACQUIRING' || data.state === 'WAITING';
        if (data.session > 0 && (selectedSession === 0 || (running && selectedSession === lastLiveSession))) {
          selectedSession = Number(data.session);
          lastLiveSession = Number(data.session);
        }
        el('startButton').disabled = !(data.state === 'IDLE' || data.state === 'FINISHED');
        el('finishButton').disabled = !(data.state === 'ACQUIRING' || data.state === 'WAITING');
        el('connection').textContent = 'Conectado à ESP32-S3 • Atualizado agora';
      } catch (error) {
        el('connection').textContent = 'Sem comunicacao com a ESP32-S3. Tentando novamente...';
      }
    }
    async function sendCommand(endpoint) {
      const message = el('controlMessage');
      try {
        const response = await fetch(endpoint, { method: 'POST', cache: 'no-store' });
        const result = await response.json();
        message.textContent = result.message || (response.ok ? 'Comando executado.' : 'Nao foi possivel executar o comando.');
        if (!response.ok) message.textContent += ' (HTTP ' + response.status + ')';
        await updateStatus();
        await loadSessions();
      } catch (error) {
        message.textContent = 'Falha de comunicacao ao enviar o comando.';
      }
    }
    function confirmFinish() {
      if (confirm('Deseja realmente finalizar o experimento atual?')) {
        sendCommand('/api/finish');
      }
    }
    async function sincronizarHorario() {
      const status = el('clockStatus');
      status.textContent = 'Relogio: sincronizando com o horario deste dispositivo...';
      try {
        const epoch = Math.floor(Date.now() / 1000);
        const response = await fetch('/api/time?epoch=' + encodeURIComponent(epoch), { cache: 'no-store' });
        const result = await response.json();
        status.textContent = result.message || (response.ok ? 'Relogio sincronizado.' : 'Nao foi possivel sincronizar o relogio.');
      } catch (error) {
        status.textContent = 'Relogio: falha ao sincronizar. Recarregue a pagina antes de iniciar a sessao.';
      }
    }
    sincronizarHorario();
    updateStatus();
    loadSessions();
    setInterval(updateStatus, 1000);
    setInterval(() => { if (selectedSession > 0) loadGraph(selectedSession); }, 5000);
  </script>
</body>
</html>
)rawliteral";


// =====================================================
// 2. ESTADOS DO EXPERIMENTO
// =====================================================

enum Estado {
  IDLE,
  ACQUIRING,
  WAITING,
  ERROR,
  FINISHED
};

Estado estado = IDLE;


// =====================================================
// 3. STATUS DAS SESSOES
// =====================================================

enum StatusSessao {
  STATUS_LEGADA,
  STATUS_EM_ANDAMENTO,
  STATUS_FINALIZADA,
  STATUS_INTERROMPIDA,
  STATUS_INDETERMINADO
};


// =====================================================
// 4. VARIAVEIS GLOBAIS
// =====================================================

uint16_t numeroSessao = 0;
uint16_t numeroPonto = 0;
uint16_t pontosValidos = 0;

bool sessaoAtiva = false;
bool sistemaPronto = false;

char arquivoAtual[32] = "";

uint32_t inicioExperimento = 0;
uint32_t inicioEspera = 0;
uint32_t proximaAmostraMs = 0;

uint8_t indiceAmostra = 0;

float somaTemperaturas = 0.0;
bool conjuntoValido = true;

// Ultima leitura disponibilizada para a interface web.
float ultimaTemperatura = 0.0;
bool leituraTemperaturaDisponivel = false;
bool ultimaTemperaturaValida = false;

// Relogio interno: sincronizado pelo navegador ao abrir a interface.
bool relogioSincronizado = false;

bool obterDataHoraAtual(char *destino, size_t tamanho) {
  if (!relogioSincronizado || destino == nullptr || tamanho == 0) return false;

  time_t agora = time(nullptr);
  if (agora < 1704067200) return false;  // Antes de 01/01/2024: horario nao confiavel.

  struct tm horarioLocal;
  if (localtime_r(&agora, &horarioLocal) == nullptr) return false;

  return strftime(destino, tamanho, "%d/%m/%Y %H:%M:%S", &horarioLocal) > 0;
}

bool lerDataHoraSessao(uint16_t numero, char *destino, size_t tamanho) {
  if (destino == nullptr || tamanho == 0) return false;

  char caminho[32];
  snprintf(caminho, sizeof(caminho), "/sessao_%04u.csv", numero);
  File arquivo = LittleFS.open(caminho, "r");
  if (!arquivo || arquivo.isDirectory()) {
    if (arquivo) arquivo.close();
    return false;
  }

  // A primeira linha e o cabecalho CSV; a segunda pode conter a data/hora.
  arquivo.readStringUntil('\n');
  String linha = arquivo.readStringUntil('\n');
  arquivo.close();
  linha.trim();

  const String prefixo = "# inicio_data_hora=";
  if (!linha.startsWith(prefixo)) return false;

  String valor = linha.substring(prefixo.length());
  if (valor.length() == 0 || valor.length() >= tamanho) return false;
  strlcpy(destino, valor.c_str(), tamanho);
  return true;
}

// Debounce do botao fisico
bool ultimaLeituraBotao = HIGH;
bool estadoBotaoEstavel = HIGH;
uint32_t instanteMudancaBotao = 0;
const uint32_t TEMPO_DEBOUNCE_BOTAO = 50;

// Controle nao bloqueante do LED de status
bool estadoLed = false;
uint32_t instanteUltimoPiscaLed = 0;
const uint32_t INTERVALO_PISCA_LED = 500;


// =====================================================
// 5. DRIVER MAX6675
// =====================================================

uint16_t lerDadosMAX6675() {

  uint16_t dados = 0;

  digitalWrite(PIN_CS, LOW);
  delayMicroseconds(5);

  for (int i = 15; i >= 0; i--) {

    digitalWrite(PIN_SCK, HIGH);
    delayMicroseconds(5);

    dados <<= 1;

    if (digitalRead(PIN_SO)) {
      dados |= 1;
    }

    digitalWrite(PIN_SCK, LOW);
    delayMicroseconds(5);
  }

  digitalWrite(PIN_CS, HIGH);

  return dados;
}


bool obterTemperatura(
  float &temperatura,
  uint16_t &dados
) {

  dados = lerDadosMAX6675();

  // D2 = 1: termopar desconectado
  if (dados & 0x04) {
    return false;
  }

  temperatura = ((dados >> 3) & 0x0FFF) * 0.25;

  return true;
}


// =====================================================
// 6. IDENTIFICACAO DE ARQUIVOS
// =====================================================

// Extrai o numero de um arquivo no formato:
// sessao_0001.csv
//
// Aceita tanto:
// /sessao_0001.csv
// sessao_0001.csv

bool extrairNumeroSessao(
  const char *nomeArquivo,
  uint16_t &numero
) {

  if (nomeArquivo == nullptr) {
    return false;
  }

  // Localiza o nome do arquivo sem o caminho.
  const char *base = strrchr(nomeArquivo, '/');

  if (base != nullptr) {
    base++;
  } else {
    base = nomeArquivo;
  }

  unsigned int valor = 0;
  int caracteresLidos = 0;

  int resultado = sscanf(
    base,
    "sessao_%5u.csv%n",
    &valor,
    &caracteresLidos
  );

  if (resultado != 1) {
    return false;
  }

  // Verifica se o nome terminou exatamente em .csv.
  if (base[caracteresLidos] != '\0') {
    return false;
  }

  if (valor == 0 || valor > 65535) {
    return false;
  }

  numero = (uint16_t)valor;

  return true;
}


// =====================================================
// 7. REDE WI-FI E SERVIDOR WEB
// =====================================================

// Declaracoes antecipadas das funcoes de controle.
void iniciarExperimento();
void finalizarExperimento();

const char *textoEstado(Estado estadoAtual) {

  switch (estadoAtual) {
    case IDLE:      return "IDLE";
    case ACQUIRING: return "ACQUIRING";
    case WAITING:   return "WAITING";
    case ERROR:     return "ERROR";
    case FINISHED:  return "FINISHED";
  }

  return "UNKNOWN";
}


void responderIniciar() {

  iniciarExperimento();

  if (sessaoAtiva && (estado == ACQUIRING || estado == WAITING)) {
    servidor.send(200, "application/json; charset=utf-8",
                  "{\"ok\":true,\"message\":\"Experimento iniciado.\"}");
  } else {
    servidor.send(409, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Nao foi possivel iniciar. Verifique o estado do sistema e o Monitor Serial.\"}");
  }
}


void responderFinalizar() {

  if (!sessaoAtiva) {
    servidor.send(409, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Nao existe experimento ativo.\"}");
    return;
  }

  finalizarExperimento();

  if (!sessaoAtiva && estado == FINISHED) {
    servidor.send(200, "application/json; charset=utf-8",
                  "{\"ok\":true,\"message\":\"Experimento finalizado e status gravado.\"}");
  } else {
    servidor.send(500, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Falha ao confirmar a finalizacao. Consulte o Monitor Serial.\"}");
  }
}


void responderSincronizarHorario() {
  if (sessaoAtiva) {
    servidor.send(409, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Sessao em andamento: o horario nao sera alterado.\"}");
    return;
  }

  if (!servidor.hasArg("epoch")) {
    servidor.send(400, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Horario nao informado pelo navegador.\"}");
    return;
  }

  String argumento = servidor.arg("epoch");
  if (argumento.length() < 10 || argumento.length() > 12) {
    servidor.send(400, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Horario recebido invalido.\"}");
    return;
  }
  for (size_t i = 0; i < argumento.length(); i++) {
    if (argumento[i] < '0' || argumento[i] > '9') {
      servidor.send(400, "application/json; charset=utf-8",
                    "{\"ok\":false,\"message\":\"Horario recebido invalido.\"}");
      return;
    }
  }

  unsigned long long epoch = strtoull(argumento.c_str(), nullptr, 10);
  if (epoch < 1704067200ULL || epoch > 4102444800ULL) {
    servidor.send(400, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Data fora do intervalo permitido.\"}");
    return;
  }

  struct timeval tv;
  tv.tv_sec = (time_t)epoch;
  tv.tv_usec = 0;
  if (settimeofday(&tv, nullptr) != 0) {
    servidor.send(500, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Falha ao ajustar o relogio interno.\"}");
    return;
  }

  relogioSincronizado = true;
  char dataHora[32] = "";
  obterDataHoraAtual(dataHora, sizeof(dataHora));
  Serial.print("Relogio sincronizado pelo navegador: ");
  Serial.println(dataHora);

  String resposta = String("{\"ok\":true,\"message\":\"Relogio sincronizado: ") + dataHora + "\"}";
  servidor.send(200, "application/json; charset=utf-8", resposta);
}


void responderStatus() {

  char json[320];
  char temperaturaJson[20];

  if (leituraTemperaturaDisponivel && ultimaTemperaturaValida) {
    snprintf(temperaturaJson, sizeof(temperaturaJson), "%.2f", ultimaTemperatura);
  } else {
    strcpy(temperaturaJson, "null");
  }

  snprintf(
    json,
    sizeof(json),
    "{\"state\":\"%s\",\"session\":%u,\"points\":%u,\"valid_points\":%u,\"temperature\":%s,\"reading_available\":%s,\"thermocouple_ok\":%s,\"clients\":%u,\"storage_free\":%lu}",
    textoEstado(estado),
    numeroSessao,
    numeroPonto,
    pontosValidos,
    temperaturaJson,
    leituraTemperaturaDisponivel ? "true" : "false",
    (leituraTemperaturaDisponivel && ultimaTemperaturaValida) ? "true" : "false",
    (unsigned int)WiFi.softAPgetStationNum(),
    (unsigned long)obterEspacoLivre()
  );

  servidor.send(200, "application/json; charset=utf-8", json);
}


void responderListaSessoes() {

  String json;
  json.reserve(2048);
  json = "{\"sessions\":[";

  File raiz = LittleFS.open("/");
  if (!raiz) {
    servidor.send(500, "application/json; charset=utf-8",
                  "{\"ok\":false,\"message\":\"Falha ao acessar LittleFS.\"}");
    return;
  }

  bool primeiro = true;
  File arquivo = raiz.openNextFile();
  while (arquivo) {
    uint16_t numero;
    if (extrairNumeroSessao(arquivo.name(), numero)) {
      char nome[32];
      snprintf(nome, sizeof(nome), "sessao_%04u.csv", numero);
      String item = "{\"session\":" + String(numero);
      item += ",\"filename\":\"" + String(nome) + "\"";
      item += ",\"bytes\":" + String((unsigned long)arquivo.size());
      char dataHora[32] = "";
      if (lerDataHoraSessao(numero, dataHora, sizeof(dataHora))) {
        item += ",\"datetime\":\"" + String(dataHora) + "\"";
      } else {
        item += ",\"datetime\":null";
      }
      item += ",\"status\":\"" + String(textoStatus(lerStatusSessao(numero))) + "\"}";
      if (!primeiro) json += ",";
      json += item;
      primeiro = false;
    }
    arquivo.close();
    arquivo = raiz.openNextFile();
  }
  raiz.close();

  json += "]}";
  servidor.send(200, "application/json; charset=utf-8", json);
}


void responderDownloadSessao() {

  if (!servidor.hasArg("session")) {
    servidor.send(400, "text/plain; charset=utf-8", "Numero da sessao nao informado.");
    return;
  }

  String argumento = servidor.arg("session");
  if (argumento.length() == 0 || argumento.length() > 5) {
    servidor.send(400, "text/plain; charset=utf-8", "Numero da sessao invalido.");
    return;
  }

  for (size_t i = 0; i < argumento.length(); i++) {
    if (argumento[i] < '0' || argumento[i] > '9') {
      servidor.send(400, "text/plain; charset=utf-8", "Numero da sessao invalido.");
      return;
    }
  }

  unsigned long numero = strtoul(argumento.c_str(), nullptr, 10);
  if (numero == 0 || numero > 65535) {
    servidor.send(400, "text/plain; charset=utf-8", "Numero da sessao fora do intervalo.");
    return;
  }

  char caminho[32];
  char nomeDownload[32];
  snprintf(caminho, sizeof(caminho), "/sessao_%04lu.csv", numero);
  snprintf(nomeDownload, sizeof(nomeDownload), "sessao_%04lu.csv", numero);

  if (!LittleFS.exists(caminho)) {
    servidor.send(404, "text/plain; charset=utf-8", "Sessao nao encontrada.");
    return;
  }

  File arquivo = LittleFS.open(caminho, "r");
  if (!arquivo || arquivo.isDirectory()) {
    if (arquivo) arquivo.close();
    servidor.send(500, "text/plain; charset=utf-8", "Nao foi possivel abrir o CSV.");
    return;
  }

  servidor.sendHeader("Content-Disposition", String("attachment; filename=\"") + nomeDownload + "\"");
  servidor.sendHeader("Cache-Control", "no-store");
  servidor.streamFile(arquivo, "text/csv; charset=utf-8");
  arquivo.close();
}


void responderSerieSessao() {

  uint16_t sessao = numeroSessao;

  if (servidor.hasArg("session")) {
    String argumento = servidor.arg("session");
    if (argumento.length() == 0 || argumento.length() > 5) {
      servidor.send(400, "application/json", "{\"error\":\"Sessao invalida\"}");
      return;
    }
    for (size_t i = 0; i < argumento.length(); i++) {
      if (argumento[i] < '0' || argumento[i] > '9') {
        servidor.send(400, "application/json", "{\"error\":\"Sessao invalida\"}");
        return;
      }
    }
    unsigned long valor = strtoul(argumento.c_str(), nullptr, 10);
    if (valor == 0 || valor > 65535) {
      servidor.send(400, "application/json", "{\"error\":\"Sessao fora do intervalo\"}");
      return;
    }
    sessao = (uint16_t)valor;
  }

  if (sessao == 0) {
    servidor.send(404, "application/json", "{\"error\":\"Nenhuma sessao disponivel\"}");
    return;
  }

  char caminho[32];
  snprintf(caminho, sizeof(caminho), "/sessao_%04u.csv", sessao);
  File arquivo = LittleFS.open(caminho, "r");
  if (!arquivo || arquivo.isDirectory()) {
    if (arquivo) arquivo.close();
    servidor.send(404, "application/json", "{\"error\":\"Sessao nao encontrada\"}");
    return;
  }

  servidor.setContentLength(CONTENT_LENGTH_UNKNOWN);
  servidor.send(200, "application/json; charset=utf-8", "");
  char inicio[64];
  snprintf(inicio, sizeof(inicio), "{\"session\":%u,\"points\":[", sessao);
  servidor.sendContent(inicio);

  // Ignorar o cabecalho CSV.
  arquivo.readStringUntil('\n');
  bool primeiro = true;
  String bloco;
  bloco.reserve(1200);

  while (arquivo.available()) {
    String linha = arquivo.readStringUntil('\n');
    linha.trim();
    if (linha.length() == 0) continue;

    int c1 = linha.indexOf(',');
    int c2 = c1 < 0 ? -1 : linha.indexOf(',', c1 + 1);
    int c3 = c2 < 0 ? -1 : linha.indexOf(',', c2 + 1);
    int c4 = c3 < 0 ? -1 : linha.indexOf(',', c3 + 1);
    if (c1 < 0 || c2 < 0 || c3 < 0 || c4 < 0) continue;

    unsigned long tempoMs = strtoul(linha.substring(c2 + 1, c3).c_str(), nullptr, 10);
    String temperaturaTexto = linha.substring(c3 + 1, c4);
    String statusTexto = linha.substring(c4 + 1);
    bool valido = temperaturaTexto.length() > 0 && statusTexto == "VALIDO";

    char ponto[112];
    if (valido) {
      float temperatura = temperaturaTexto.toFloat();
      snprintf(ponto, sizeof(ponto), "%s{\"t\":%.3f,\"temp\":%.2f,\"valid\":true}", primeiro ? "" : ",", tempoMs / 1000.0, temperatura);
    } else {
      snprintf(ponto, sizeof(ponto), "%s{\"t\":%.3f,\"temp\":null,\"valid\":false}", primeiro ? "" : ",", tempoMs / 1000.0);
    }
    primeiro = false;
    bloco += ponto;

    if (bloco.length() >= 900) {
      servidor.sendContent(bloco);
      bloco = "";
    }
  }

  if (bloco.length() > 0) servidor.sendContent(bloco);
  servidor.sendContent("]}");
  servidor.sendContent("");
  arquivo.close();
}


void iniciarRedeWiFi() {

  Serial.println();
  Serial.println("=== INICIALIZANDO REDE WI-FI ===");

  WiFi.mode(WIFI_AP);

  if (!WiFi.softAPConfig(enderecoIP, gateway, mascara)) {
    Serial.println("ERRO: Nao foi possivel configurar o endereco IP.");
    return;
  }

  if (!WiFi.softAP(NOME_REDE, SENHA_REDE)) {
    Serial.println("ERRO: Nao foi possivel iniciar o Access Point.");
    WiFi.mode(WIFI_OFF);
    return;
  }

  servidor.on("/", HTTP_GET, []() {
    servidor.send(200, "text/html; charset=utf-8", PAGINA_INICIAL);
  });

  servidor.on("/api/status", HTTP_GET, responderStatus);
  servidor.on("/api/time", HTTP_GET, responderSincronizarHorario);
  servidor.on("/api/start", HTTP_POST, responderIniciar);
  servidor.on("/api/finish", HTTP_POST, responderFinalizar);
  servidor.on("/api/sessions", HTTP_GET, responderListaSessoes);
  servidor.on("/api/series", HTTP_GET, responderSerieSessao);
  servidor.on("/api/download", HTTP_GET, responderDownloadSessao);

  servidor.onNotFound([]() {
    servidor.send(404, "text/plain; charset=utf-8", "Pagina nao encontrada.");
  });

  servidor.begin();
  servidorIniciado = true;

  Serial.println("Access Point iniciado!");
  Serial.print("Rede Wi-Fi: ");
  Serial.println(NOME_REDE);
  Serial.print("Senha: ");
  Serial.println(SENHA_REDE);
  Serial.print("Endereco da pagina: http://");
  Serial.println(WiFi.softAPIP());
  Serial.println("Servidor web iniciado na porta 80.");
}


// =====================================================
// 8. SISTEMA DE ARQUIVOS
// =====================================================

size_t obterEspacoLivre() {

  return LittleFS.totalBytes() - LittleFS.usedBytes();
}


bool verificarEspaco(size_t bytesNecessarios) {

  size_t espacoLivre = obterEspacoLivre();

  if (espacoLivre < bytesNecessarios + RESERVA_MEMORIA) {

    Serial.println("ERRO: Espaco insuficiente na memoria.");

    Serial.print("Espaco livre: ");
    Serial.println(espacoLivre);

    Serial.print("Necessario: ");
    Serial.println(bytesNecessarios + RESERVA_MEMORIA);

    return false;
  }

  return true;
}


bool inicializarLittleFS() {

  // false: nao formatar automaticamente em caso de falha.
  if (!LittleFS.begin(false)) {

    Serial.println("ERRO: Falha ao montar LittleFS.");
    Serial.println("Nenhum dado sera formatado.");

    return false;
  }

  Serial.println("LittleFS inicializado!");

  Serial.print("Espaco total: ");
  Serial.println(LittleFS.totalBytes());

  Serial.print("Espaco utilizado: ");
  Serial.println(LittleFS.usedBytes());

  Serial.print("Espaco livre: ");
  Serial.println(obterEspacoLivre());

  return true;
}


// =====================================================
// 9. VERIFICACAO DE GRAVACAO
// =====================================================

bool verificarGravacao(
  const char *nomeArquivo,
  const char *conteudoEsperado,
  size_t tamanhoEsperado
) {

  File arquivo = LittleFS.open(nomeArquivo, "r");

  if (!arquivo) {
    return false;
  }

  if (arquivo.size() != tamanhoEsperado) {

    arquivo.close();
    return false;
  }

  size_t indice = 0;
  bool correto = true;

  while (arquivo.available()) {

    char caractere = arquivo.read();

    if (indice >= tamanhoEsperado ||
        caractere != conteudoEsperado[indice]) {

      correto = false;
      break;
    }

    indice++;
  }

  arquivo.close();

  return correto && indice == tamanhoEsperado;
}


// =====================================================
// 10. NOMES DOS ARQUIVOS DE STATUS
// =====================================================

void nomeArquivoStatus(
  uint16_t sessao,
  char *destino,
  size_t tamanho
) {

  snprintf(
    destino,
    tamanho,
    "/sessao_%04u.status",
    sessao
  );
}


// =====================================================
// 11. GRAVACAO DOS STATUS
// =====================================================

bool gravarStatusSessao(
  uint16_t sessao,
  const char *status
) {

  char nome[32];

  nomeArquivoStatus(
    sessao,
    nome,
    sizeof(nome)
  );

  char conteudo[40];

  snprintf(
    conteudo,
    sizeof(conteudo),
    "%s\n",
    status
  );

  size_t tamanho = strlen(conteudo);

  if (!verificarEspaco(tamanho)) {
    return false;
  }

  File arquivo = LittleFS.open(nome, "w");

  if (!arquivo) {

    Serial.println("ERRO: Nao foi possivel abrir status.");
    return false;
  }

  size_t bytesEscritos = arquivo.print(conteudo);

  arquivo.flush();
  arquivo.close();

  if (bytesEscritos != tamanho) {
    return false;
  }

  if (!verificarGravacao(
    nome,
    conteudo,
    tamanho
  )) {

    Serial.println("ERRO: Verificacao do status falhou.");
    return false;
  }

  return true;
}


// =====================================================
// 12. LEITURA DOS STATUS
// =====================================================

StatusSessao lerStatusSessao(uint16_t sessao) {

  char nome[32];

  nomeArquivoStatus(
    sessao,
    nome,
    sizeof(nome)
  );

  if (!LittleFS.exists(nome)) {
    return STATUS_LEGADA;
  }

  File arquivo = LittleFS.open(nome, "r");

  if (!arquivo) {
    return STATUS_INDETERMINADO;
  }

  String status = arquivo.readStringUntil('\n');

  arquivo.close();

  status.trim();

  if (status == "EM_ANDAMENTO") {
    return STATUS_EM_ANDAMENTO;
  }

  if (status == "FINALIZADA") {
    return STATUS_FINALIZADA;
  }

  if (status == "INTERROMPIDA") {
    return STATUS_INTERROMPIDA;
  }

  return STATUS_INDETERMINADO;
}


const char *textoStatus(StatusSessao status) {

  switch (status) {

    case STATUS_LEGADA:
      return "LEGADA_SEM_STATUS";

    case STATUS_EM_ANDAMENTO:
      return "EM_ANDAMENTO";

    case STATUS_FINALIZADA:
      return "FINALIZADA";

    case STATUS_INTERROMPIDA:
      return "INTERROMPIDA";

    case STATUS_INDETERMINADO:
      return "STATUS_INDETERMINADO";
  }

  return "STATUS_INDETERMINADO";
}


// =====================================================
// 13. LOCALIZAR A PROXIMA SESSAO
// =====================================================

bool encontrarProximaSessao(
  uint32_t &proxima,
  uint32_t &ultima
) {

  proxima = 1;
  ultima = 0;

  // A variavel raiz existe somente nesta funcao.
  File raiz = LittleFS.open("/");

  if (!raiz) {

    Serial.println("ERRO ao acessar diretorio.");
    return false;
  }

  File arquivo = raiz.openNextFile();

  while (arquivo) {

    uint16_t numero;

    if (extrairNumeroSessao(
      arquivo.name(),
      numero
    )) {

      if (numero > ultima) {
        ultima = numero;
      }
    }

    arquivo.close();

    arquivo = raiz.openNextFile();
  }

  raiz.close();

  if (ultima >= 65535) {
    return false;
  }

  proxima = ultima + 1;

  return true;
}


// =====================================================
// 14. RECUPERACAO DE SESSOES
// =====================================================

void recuperarEstadosSessoes() {

  Serial.println();
  Serial.println("=== RECUPERACAO DE SESSOES ===");

  // A variavel raiz pertence exclusivamente
  // a esta funcao.
  File raiz = LittleFS.open("/");

  if (!raiz) {

    Serial.println("ERRO ao acessar diretorio.");
    return;
  }

  File arquivo = raiz.openNextFile();

  while (arquivo) {

    uint16_t numero;

    if (extrairNumeroSessao(
      arquivo.name(),
      numero
    )) {

      StatusSessao status = lerStatusSessao(numero);

      Serial.print("Sessao ");
      Serial.print(numero);
      Serial.print(": ");
      Serial.println(textoStatus(status));

      if (status == STATUS_EM_ANDAMENTO) {

        Serial.println(
          "Sessao interrompida. Atualizando status..."
        );

        if (!gravarStatusSessao(
          numero,
          "INTERROMPIDA"
        )) {

          Serial.println(
            "ERRO: Nao foi possivel atualizar status."
          );
        }
      }

      else if (status == STATUS_INDETERMINADO) {

        Serial.println(
          "AVISO: Status invalido ou inacessivel."
        );
      }
    }

    arquivo.close();

    arquivo = raiz.openNextFile();
  }

  raiz.close();

  Serial.println("Recuperacao concluida.");
}


// =====================================================
// 15. RESTAURAR ULTIMA SESSAO
// =====================================================

void restaurarUltimaSessao() {

  uint32_t proxima;
  uint32_t ultima;

  if (!encontrarProximaSessao(
    proxima,
    ultima
  )) {

    Serial.println(
      "Nao foi possivel verificar as sessoes."
    );

    return;
  }

  if (ultima == 0) {

    Serial.println("Nenhuma sessao anterior encontrada.");
    return;
  }

  numeroSessao = (uint16_t)ultima;

  snprintf(
    arquivoAtual,
    sizeof(arquivoAtual),
    "/sessao_%04lu.csv",
    (unsigned long)ultima
  );

  Serial.println();
  Serial.println("Ultima sessao encontrada.");

  Serial.print("Sessao: ");
  Serial.println(numeroSessao);

  Serial.print("Arquivo: ");
  Serial.println(arquivoAtual);

  Serial.print("Status: ");
  Serial.println(
    textoStatus(lerStatusSessao(numeroSessao))
  );
}


// =====================================================
// 16. CRIAR NOVA SESSAO
// =====================================================

bool criarSessao() {

  uint32_t candidato;
  uint32_t ultima;

  if (!encontrarProximaSessao(
    candidato,
    ultima
  )) {

    Serial.println(
      "ERRO: Nao foi possivel determinar proxima sessao."
    );

    return false;
  }

  if (candidato > 65535) {

    Serial.println("ERRO: Limite de sessoes atingido.");
    return false;
  }

  char novoArquivo[32];
  char nomeStatus[32];

  snprintf(
    novoArquivo,
    sizeof(novoArquivo),
    "/sessao_%04lu.csv",
    (unsigned long)candidato
  );

  nomeArquivoStatus(
    (uint16_t)candidato,
    nomeStatus,
    sizeof(nomeStatus)
  );

  // Nao sobrescrever arquivos existentes.
  while (
    LittleFS.exists(novoArquivo) ||
    LittleFS.exists(nomeStatus)
  ) {

    candidato++;

    if (candidato > 65535) {

      Serial.println("Limite de sessoes atingido.");
      return false;
    }

    snprintf(
      novoArquivo,
      sizeof(novoArquivo),
      "/sessao_%04lu.csv",
      (unsigned long)candidato
    );

    nomeArquivoStatus(
      (uint16_t)candidato,
      nomeStatus,
      sizeof(nomeStatus)
    );
  }

  char cabecalho[160];
  const char *cabecalhoCSV = "sessao,ponto,tempo_ms,temperatura_C,status\n";
  char dataHoraInicio[32] = "";
  if (obterDataHoraAtual(dataHoraInicio, sizeof(dataHoraInicio))) {
    snprintf(cabecalho, sizeof(cabecalho), "%s# inicio_data_hora=%s\n", cabecalhoCSV, dataHoraInicio);
  } else {
    strlcpy(cabecalho, cabecalhoCSV, sizeof(cabecalho));
    Serial.println("AVISO: sessao sera criada sem data/hora confiavel; sincronize pela interface web antes da proxima sessao.");
  }

  size_t tamanhoCabecalho = strlen(cabecalho);

  if (!verificarEspaco(tamanhoCabecalho)) {
    return false;
  }

  File arquivo = LittleFS.open(novoArquivo, "w");

  if (!arquivo) {

    Serial.println("ERRO: Nao foi possivel criar CSV.");
    return false;
  }

  size_t bytesEscritos = arquivo.print(cabecalho);

  arquivo.flush();
  arquivo.close();

  if (bytesEscritos != tamanhoCabecalho) {
    return false;
  }

  if (!verificarGravacao(
    novoArquivo,
    cabecalho,
    tamanhoCabecalho
  )) {

    Serial.println("ERRO ao verificar cabecalho.");
    return false;
  }

  // Registrar o estado inicial antes de ativar a sessao.
  if (!gravarStatusSessao(
    (uint16_t)candidato,
    "EM_ANDAMENTO"
  )) {

    Serial.println("ERRO ao gravar status inicial.");
    return false;
  }

  numeroSessao = (uint16_t)candidato;

  strcpy(
    arquivoAtual,
    novoArquivo
  );

  sessaoAtiva = true;

  Serial.println();
  Serial.println("Nova sessao criada!");

  Serial.print("Arquivo: ");
  Serial.println(arquivoAtual);

  Serial.println("Status: EM_ANDAMENTO");

  return true;
}


// =====================================================
// 17. REGISTRAR PONTO NO CSV
// =====================================================

bool registrarPonto(
  bool valido,
  float temperatura
) {

  uint16_t proximoPonto = numeroPonto + 1;

  uint32_t tempoMs = millis() - inicioExperimento;

  char linha[128];

  if (valido) {

    snprintf(
      linha,
      sizeof(linha),
      "%u,%u,%lu,%.2f,VALIDO\n",
      numeroSessao,
      proximoPonto,
      (unsigned long)tempoMs,
      temperatura
    );

  } else {

    snprintf(
      linha,
      sizeof(linha),
      "%u,%u,%lu,,TERMOPAR_DESCONECTADO\n",
      numeroSessao,
      proximoPonto,
      (unsigned long)tempoMs
    );
  }

  size_t tamanho = strlen(linha);

  if (!verificarEspaco(tamanho)) {
    return false;
  }

  File arquivo = LittleFS.open(arquivoAtual, "a");

  if (!arquivo) {

    Serial.println("ERRO ao abrir CSV.");
    return false;
  }

  size_t bytesEscritos = arquivo.print(linha);

  arquivo.flush();
  arquivo.close();

  if (bytesEscritos != tamanho) {

    Serial.println("ERRO na gravacao do ponto.");
    return false;
  }

  // Verificar os bytes finais do arquivo.
  File leitura = LittleFS.open(arquivoAtual, "r");

  if (!leitura) {

    Serial.println("ERRO ao verificar CSV.");
    return false;
  }

  size_t tamanhoArquivo = leitura.size();

  if (tamanhoArquivo < tamanho) {

    leitura.close();
    return false;
  }

  if (!leitura.seek(
    tamanhoArquivo - tamanho,
    SeekSet
  )) {

    leitura.close();
    return false;
  }

  char trecho[128];

  size_t bytesLidos = leitura.readBytes(
    trecho,
    tamanho
  );

  leitura.close();

  if (
    bytesLidos != tamanho ||
    memcmp(trecho, linha, tamanho) != 0
  ) {

    Serial.println("ERRO: Verificacao da linha falhou.");
    return false;
  }

  // Atualizar contadores somente apos verificacao.
  numeroPonto = proximoPonto;

  if (valido) {
    pontosValidos++;
  }

  Serial.print("Ponto registrado: ");
  Serial.println(numeroPonto);

  if (valido) {

    Serial.print("Temperatura media: ");
    Serial.print(temperatura, 2);
    Serial.println(" C");

  } else {

    Serial.println(
      "PONTO INVALIDO: TERMOPAR DESCONECTADO"
    );
  }

  return true;
}


// =====================================================
// 18. INICIAR AQUISICAO
// =====================================================

void iniciarAquisicao() {

  estado = ACQUIRING;

  indiceAmostra = 0;
  somaTemperaturas = 0.0;
  conjuntoValido = true;

  proximaAmostraMs = millis();

  Serial.println();
  Serial.println("Iniciando aquisicao...");
}


// =====================================================
// 19. FINALIZAR AQUISICAO
// =====================================================

void finalizarAquisicao() {

  float temperaturaMedia = 0.0;

  if (conjuntoValido) {

    temperaturaMedia =
      somaTemperaturas / NUM_AMOSTRAS;
  }

  if (!registrarPonto(
    conjuntoValido,
    temperaturaMedia
  )) {

    estado = ERROR;
    sessaoAtiva = false;

    Serial.println(
      "Experimento interrompido por erro de armazenamento."
    );

    return;
  }

  inicioEspera = millis();

  estado = WAITING;

  Serial.println("Aguardando proxima aquisicao...");
}


// =====================================================
// 20. PROCESSAR AQUISICAO
// =====================================================

void processarAquisicao() {

  if (
    (int32_t)(millis() - proximaAmostraMs) < 0
  ) {
    return;
  }

  float temperatura;
  uint16_t dados;

  bool leituraValida = obterTemperatura(
    temperatura,
    dados
  );

  leituraTemperaturaDisponivel = true;
  ultimaTemperaturaValida = leituraValida;
  if (leituraValida) {
    ultimaTemperatura = temperatura;
    digitalWrite(PIN_LED_ALERTA, temperatura >= LIMIAR_TEMPERATURA_ALERTA ? HIGH : LOW);
  } else {
    // Sem leitura valida, nao manter um alerta baseado em temperatura antiga.
    digitalWrite(PIN_LED_ALERTA, LOW);
  }

  indiceAmostra++;

  Serial.print("Leitura ");
  Serial.print(indiceAmostra);
  Serial.print(": ");

  if (leituraValida) {

    Serial.print(temperatura, 2);
    Serial.println(" C");

    somaTemperaturas += temperatura;

  } else {

    conjuntoValido = false;

    Serial.print("ERRO - Dados SPI: 0x");
    Serial.println(dados, HEX);
  }

  if (indiceAmostra >= NUM_AMOSTRAS) {

    finalizarAquisicao();

  } else {

    proximaAmostraMs =
      millis() + INTERVALO_AMOSTRAS;
  }
}


// =====================================================
// 21. INICIAR EXPERIMENTO
// =====================================================

void iniciarExperimento() {

  if (!sistemaPronto) {

    Serial.println("Sistema nao esta pronto.");
    return;
  }

  if (
    estado != IDLE &&
    estado != FINISHED
  ) {

    Serial.println(
      "Nao e possivel iniciar neste estado."
    );

    return;
  }

  if (sessaoAtiva) {

    Serial.println("Ja existe uma sessao ativa.");
    return;
  }

  numeroPonto = 0;
  pontosValidos = 0;

  if (!criarSessao()) {

    estado = ERROR;
    return;
  }

  inicioExperimento = millis();

  Serial.println();
  Serial.println("================================");
  Serial.println("EXPERIMENTO INICIADO");
  Serial.println("================================");

  iniciarAquisicao();
}


// =====================================================
// 22. FINALIZAR EXPERIMENTO
// =====================================================

void finalizarExperimento() {

  if (!sessaoAtiva) {

    Serial.println("Nao existe experimento ativo.");
    return;
  }

  // O status precisa ser gravado e verificado
  // antes de alterar o estado em memoria.

  if (!gravarStatusSessao(
    numeroSessao,
    "FINALIZADA"
  )) {

    sessaoAtiva = false;
    estado = ERROR;

    Serial.println();
    Serial.println(
      "ERRO: Nao foi possivel confirmar a finalizacao."
    );

    return;
  }

  sessaoAtiva = false;
  estado = FINISHED;

  Serial.println();
  Serial.println("================================");
  Serial.println("EXPERIMENTO FINALIZADO");
  Serial.println("================================");

  Serial.print("Sessao: ");
  Serial.println(numeroSessao);

  Serial.print("Total de pontos: ");
  Serial.println(numeroPonto);

  Serial.print("Pontos validos: ");
  Serial.println(pontosValidos);

  Serial.print("Arquivo: ");
  Serial.println(arquivoAtual);

  Serial.println("Status: FINALIZADA");
}


// =====================================================
// 23. PROCESSAR EXPERIMENTO
// =====================================================

void processarExperimento() {

  // Limite absoluto de duracao, aplicado a qualquer forma de inicio.
  if (sessaoAtiva && (uint32_t)(millis() - inicioExperimento) >= DURACAO_MAXIMA_SESSAO_MS) {
    Serial.println();
    Serial.println("LIMITE DE 5 HORAS ATINGIDO: finalizando automaticamente a sessao.");
    finalizarExperimento();
    return;
  }

  switch (estado) {

    case IDLE:
      break;

    case ACQUIRING:
      processarAquisicao();
      break;

    case WAITING:

      if (
        millis() - inicioEspera >= INTERVALO_PONTOS
      ) {

        iniciarAquisicao();
      }

      break;

    case ERROR:
      break;

    case FINISHED:
      break;
  }
}


// =====================================================
// 24. LISTAR SESSOES
// =====================================================

void listarSessoes() {

  Serial.println();
  Serial.println("=== SESSOES ARMAZENADAS ===");

  // A variavel raiz pertence somente a esta funcao.
  File raiz = LittleFS.open("/");

  if (!raiz) {

    Serial.println("ERRO ao acessar diretorio.");
    return;
  }

  File arquivo = raiz.openNextFile();

  uint16_t total = 0;

  while (arquivo) {

    uint16_t numero;

    if (extrairNumeroSessao(
      arquivo.name(),
      numero
    )) {

      Serial.print(arquivo.name());
      Serial.print(" | ");
      Serial.print(arquivo.size());
      Serial.print(" bytes | ");

      Serial.println(
        textoStatus(lerStatusSessao(numero))
      );

      total++;
    }

    arquivo.close();

    arquivo = raiz.openNextFile();
  }

  raiz.close();

  Serial.print("Total de sessoes: ");
  Serial.println(total);
}


// =====================================================
// 25. LER ULTIMA SESSAO
// =====================================================

void lerSessaoAtual() {

  if (
    numeroSessao == 0 ||
    strlen(arquivoAtual) == 0
  ) {

    Serial.println("Nenhuma sessao encontrada.");
    return;
  }

  File arquivo = LittleFS.open(
    arquivoAtual,
    "r"
  );

  if (!arquivo) {

    Serial.println("ERRO ao abrir arquivo.");
    return;
  }

  Serial.println();
  Serial.println("=== CONTEUDO CSV ===");

  while (arquivo.available()) {

    Serial.write(arquivo.read());
  }

  arquivo.close();

  Serial.println();
  Serial.println("=== FIM DO CSV ===");
}


// =====================================================
// 26. INFORMACOES DE MEMORIA
// =====================================================

void mostrarMemoria() {

  Serial.println();
  Serial.println("=== MEMORIA LITTLEFS ===");

  Serial.print("Espaco total: ");
  Serial.print(LittleFS.totalBytes());
  Serial.println(" bytes");

  Serial.print("Espaco utilizado: ");
  Serial.print(LittleFS.usedBytes());
  Serial.println(" bytes");

  Serial.print("Espaco livre: ");
  Serial.print(obterEspacoLivre());
  Serial.println(" bytes");

  Serial.println("========================");
}


// =====================================================
// 27. COMANDOS SERIAIS
// =====================================================

void processarComando(char comando) {

  switch (comando) {

    case 'I':
      iniciarExperimento();
      break;

    case 'F':
      finalizarExperimento();
      break;

    case 'L':
      listarSessoes();
      break;

    case 'R':
      lerSessaoAtual();
      break;

    case 'M':
      mostrarMemoria();
      break;

    default:
      break;
  }
}


// =====================================================
// 28. CONTROLES FISICOS: BOTAO E LED
// =====================================================

void processarBotao() {

  bool leituraAtual = digitalRead(PIN_BOTAO);

  // Detecta qualquer mudanca bruta e reinicia a contagem do debounce.
  if (leituraAtual != ultimaLeituraBotao) {
    ultimaLeituraBotao = leituraAtual;
    instanteMudancaBotao = millis();
  }

  // Aceita a mudanca somente depois de permanecer estavel por 50 ms.
  if (
    (millis() - instanteMudancaBotao >= TEMPO_DEBOUNCE_BOTAO) &&
    (leituraAtual != estadoBotaoEstavel)
  ) {

    estadoBotaoEstavel = leituraAtual;

    // INPUT_PULLUP: LOW significa botao pressionado.
    if (estadoBotaoEstavel == LOW) {
      Serial.println("Botao fisico pressionado: solicitando inicio.");
      iniciarExperimento();
    }
  }
}


void atualizarLED() {

  // Experimento ativo: LED continuamente aceso.
  if (estado == ACQUIRING || estado == WAITING) {
    estadoLed = true;
    digitalWrite(PIN_LED, HIGH);
    return;
  }

  // Erro: LED pisca sem bloquear o loop.
  if (estado == ERROR) {
    if (millis() - instanteUltimoPiscaLed >= INTERVALO_PISCA_LED) {
      instanteUltimoPiscaLed = millis();
      estadoLed = !estadoLed;
      digitalWrite(PIN_LED, estadoLed ? HIGH : LOW);
    }
    return;
  }

  // IDLE e FINISHED: LED apagado.
  estadoLed = false;
  digitalWrite(PIN_LED, LOW);
  instanteUltimoPiscaLed = millis();
}


// =====================================================
// 29. SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  pinMode(PIN_BOTAO, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  pinMode(PIN_LED_ALERTA, OUTPUT);
  digitalWrite(PIN_LED_ALERTA, LOW);

  // Horario local do laboratorio no Brasil (UTC-3, sem horario de verao).
  setenv("TZ", "BRT3", 1);
  tzset();

  // Inicializa o debounce com o estado real do botao no boot.
  ultimaLeituraBotao = digitalRead(PIN_BOTAO);
  estadoBotaoEstavel = ultimaLeituraBotao;
  instanteMudancaBotao = millis();

  pinMode(PIN_SCK, OUTPUT);
  pinMode(PIN_CS, OUTPUT);
  pinMode(PIN_SO, INPUT);

  digitalWrite(PIN_CS, HIGH);
  digitalWrite(PIN_SCK, LOW);

  delay(500);

  Serial.println();
  Serial.println("================================");
  Serial.println("DATALOGGER V8 - RELOGIO, LIMITE 5H, ALERTA TERMICO E INTERFACE WEB");
  Serial.println("================================");

  if (!inicializarLittleFS()) {

    estado = ERROR;
    return;
  }

  // Primeiro recupera os estados anteriores.
  recuperarEstadosSessoes();

  // Depois identifica a ultima sessao.
  restaurarUltimaSessao();

  sistemaPronto = true;

  // Iniciar Wi-Fi e servidor web sem alterar o funcionamento serial.
  iniciarRedeWiFi();

  Serial.println();
  Serial.println("Comandos disponiveis:");

  Serial.println("I - Iniciar experimento");
  Serial.println("F - Finalizar experimento");
  Serial.println("L - Listar sessoes");
  Serial.println("R - Ler CSV da ultima sessao");
  Serial.println("M - Mostrar memoria");
  Serial.println("Botao GPIO 4 inicia; LED GPIO 5 indica o estado do sistema.");
  Serial.println("LED vermelho GPIO 6 acende a partir de 900 C (com leitura valida).");
  Serial.println("Cada sessao e finalizada automaticamente apos 5 horas.");
  Serial.println("Abra a interface web antes da aquisicao para sincronizar data e hora.");
  Serial.println("Grafico, historico e download CSV disponiveis na pagina web.");

  Serial.println();
  Serial.println("Sistema pronto.");
}


// =====================================================
// 30. LOOP
// =====================================================

void loop() {

  // Atender requisicoes do navegador sem bloquear a aquisicao.
  if (servidorIniciado) {
    servidor.handleClient();
  }

  while (Serial.available()) {

    char comando = Serial.read();

    // Converter letras minusculas em maiusculas.
    if (comando >= 'a' && comando <= 'z') {
      comando -= 32;
    }

    processarComando(comando);
  }

  processarBotao();
  processarExperimento();
  atualizarLED();
}
