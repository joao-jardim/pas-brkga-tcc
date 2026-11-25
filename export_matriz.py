import csv
import json
import os
from collections import defaultdict

base_dir = os.path.dirname(os.path.abspath(__file__))
csv_path = os.path.join(base_dir, 'grade_horarios.csv')
curriculum_path = os.path.join(base_dir, 'Instancias', 'curriculum.json')
matriz_csv_path = os.path.join(base_dir, 'grade_matriz.csv')
html_path = os.path.join(base_dir, 'grade_horarios.html')

days = ['Segunda-feira', 'Terça-feira', 'Quarta-feira', 'Quinta-feira', 'Sexta-feira', 'Sábado']

slots = [
    (1, '07:30-08:20'), (2, '08:20-09:10'), (3, '09:20-10:10'), (4, '10:10-11:00'),
    (5, '11:10-12:00'), (6, '12:00-13:30'), (7, '13:30-14:20'), (8, '14:20-15:10'),
    (9, '15:20-16:10'), (10, '16:10-17:10'), (11, '17:10-18:00'), (12, '18:00-18:50'),
    (13, '19:00-19:50'), (14, '19:50-20:40'), (15, '21:00-21:50'), (16, '21:50-22:40')
]

course_names = {
    "COM": "Ciência da Computação",
    "BIA": "Inteligência Artificial",
    "EST": "Estatística",
    "MTB": "Matemática (Bacharelado)",
    "MTL": "Matemática (Licenciatura)",
    "FSB": "Física (Bacharelado)",
    "FSL": "Física (Licenciatura)",
    "QUI": "Química Industrial",
    "QLI": "Química (Licenciatura)",
    "CBB": "Ciências Biológicas (Bach.)",
    "CBL": "Ciências Biológicas (Lic.)"
}

curriculum = {}
if os.path.exists(curriculum_path):
    with open(curriculum_path, 'r', encoding='utf-8') as f:
        curriculum = json.load(f)

room_grid = defaultdict(lambda: defaultdict(list))
course_grid = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
rooms_set = set()

with open(csv_path, mode='r', encoding='utf-8') as f:
    reader = csv.DictReader(f)
    for row in reader:
        r = row['NomeSala']
        rooms_set.add(r)
        d = row['NomeDia']
        sid = int(row['HorarioID'])
        code = row['CodigoDisciplina']
        is_virt = (row['SalaVirtual'] == 'SIM')
        bldg = "VIRTUAL" if is_virt else ("ICEB" if "ICEB" in r else "PSA")
        
        cell_info = {
            'code': code,
            'name': row['NomeDisciplina'],
            'turma': row['Turma'],
            'room': r,
            'building': bldg,
            'demand': row['Demanda'],
            'capacity': row['Capacidade'],
            'virtual': is_virt
        }
        
        if not is_virt:
            room_grid[r][f"{sid}_{d}"].append(cell_info)
            
        cur_list = curriculum.get(code, [])
        for item in cur_list:
            c = item['course']
            p = str(item['period'])
            course_grid[c][p][f"{sid}_{d}"].append(cell_info)

rooms_sorted = sorted(list(rooms_set))

# 1. Export grade_matriz.csv (Planilha com Dias nas Colunas e Horários nas Linhas para cada Sala)
with open(matriz_csv_path, mode='w', encoding='utf-8', newline='') as f:
    writer = csv.writer(f)
    writer.writerow(['Sala', 'Slot', 'Horario'] + days)
    for r in rooms_sorted:
        for sid, time_str in slots:
            row = [r, sid, time_str]
            for d in days:
                c_list = room_grid[r].get(f"{sid}_{d}", [])
                if c_list:
                    texts = [f"{c['name']} ({c['code']} - Turma {c['turma']})" for c in c_list]
                    row.append(" / ".join(texts))
                else:
                    row.append("")
            writer.writerow(row)

print("Exportado com sucesso: grade_matriz.csv")

# 2. Export grade_horarios.html
courses_available = []
for c_code in ["COM", "BIA", "EST", "MTB", "MTL", "FSB", "FSL", "QUI", "QLI", "CBB", "CBL"]:
    if c_code in course_grid:
        c_label = f"{course_names.get(c_code, c_code)} ({c_code})"
        periods_list = sorted([int(p) for p in course_grid[c_code].keys()])
        courses_available.append({
            'code': c_code,
            'name': c_label,
            'periods': periods_list
        })

html_header = """<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Grade de Horários - ICEB/UFOP</title>
<style>
  :root {
    --bg: #0b1120;
    --card: #1e293b;
    --card-hover: #24344d;
    --text: #f8fafc;
    --text-muted: #94a3b8;
    --accent: #38bdf8;
    --accent-glow: rgba(56, 189, 248, 0.25);
    --border: #334155;
    --iceb-color: #0284c7;
    --iceb-border: #38bdf8;
    --psa-color: #059669;
    --psa-border: #34d399;
    --virt-color: #dc2626;
  }
  * { box-sizing: border-box; }
  body {
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif;
    background: var(--bg);
    color: var(--text);
    margin: 0;
    padding: 24px;
  }
  .header {
    background: var(--card);
    padding: 20px 24px;
    border-radius: 14px;
    border: 1px solid var(--border);
    box-shadow: 0 4px 20px rgba(0,0,0,0.35);
    margin-bottom: 20px;
  }
  .header-top {
    display: flex;
    justify-content: space-between;
    align-items: center;
    flex-wrap: wrap;
    gap: 16px;
    margin-bottom: 18px;
  }
  h1 { margin: 0; font-size: 22px; color: var(--accent); display: flex; align-items: center; gap: 8px; }
  .badge-tag {
    font-size: 11px;
    background: rgba(56, 189, 248, 0.15);
    color: var(--accent);
    padding: 3px 8px;
    border-radius: 6px;
    border: 1px solid rgba(56, 189, 248, 0.3);
    font-weight: 600;
  }
  .tabs {
    display: flex;
    gap: 10px;
    background: #0f172a;
    padding: 4px;
    border-radius: 10px;
    border: 1px solid var(--border);
  }
  .tab-btn {
    background: transparent;
    border: none;
    color: var(--text-muted);
    padding: 8px 18px;
    border-radius: 8px;
    font-size: 14px;
    font-weight: 600;
    cursor: pointer;
    transition: all 0.2s;
    display: flex;
    align-items: center;
    gap: 6px;
  }
  .tab-btn.active {
    background: var(--accent);
    color: #0b1120;
    box-shadow: 0 2px 8px var(--accent-glow);
  }
  .controls-bar {
    display: flex;
    align-items: center;
    gap: 20px;
    flex-wrap: wrap;
    padding-top: 14px;
    border-top: 1px solid var(--border);
  }
  .control-group {
    display: flex;
    align-items: center;
    gap: 10px;
  }
  label { font-size: 13px; font-weight: 600; color: var(--text-muted); }
  select {
    background: #0f172a;
    color: #fff;
    border: 1px solid var(--border);
    padding: 9px 16px;
    border-radius: 8px;
    font-size: 14px;
    font-weight: 600;
    outline: none;
    cursor: pointer;
    transition: all 0.2s;
  }
  select:focus { border-color: var(--accent); box-shadow: 0 0 10px var(--accent-glow); }
  
  .legend {
    display: flex;
    gap: 14px;
    margin-left: auto;
    font-size: 12px;
  }
  .legend-item {
    display: flex;
    align-items: center;
    gap: 6px;
  }
  .dot {
    width: 10px;
    height: 10px;
    border-radius: 50%;
  }
  .dot.iceb { background: var(--iceb-border); }
  .dot.psa { background: var(--psa-border); }

  .table-container {
    overflow-x: auto;
    background: var(--card);
    border-radius: 14px;
    border: 1px solid var(--border);
    box-shadow: 0 10px 30px rgba(0,0,0,0.4);
  }
  table {
    width: 100%;
    border-collapse: collapse;
    font-size: 13px;
  }
  th, td {
    padding: 10px 12px;
    border: 1px solid var(--border);
    vertical-align: middle;
  }
  th {
    background: #070d19;
    color: var(--accent);
    font-weight: 700;
    text-transform: uppercase;
    font-size: 12px;
    letter-spacing: 0.5px;
    text-align: center;
  }
  .time-col {
    white-space: nowrap;
    font-weight: 700;
    color: var(--accent);
    background: #0d1527;
    width: 110px;
    text-align: center;
    font-size: 12px;
  }
  .class-box {
    padding: 8px 10px;
    border-radius: 8px;
    box-shadow: 0 2px 4px rgba(0,0,0,0.3);
    margin-bottom: 6px;
    transition: transform 0.15s ease, box-shadow 0.15s ease;
  }
  .class-box:last-child { margin-bottom: 0; }
  .class-box:hover {
    transform: translateY(-2px);
    box-shadow: 0 6px 14px rgba(0,0,0,0.4);
  }
  .class-box.iceb {
    background: linear-gradient(135deg, rgba(2, 132, 199, 0.4), rgba(3, 105, 161, 0.2));
    border-left: 4px solid var(--iceb-border);
  }
  .class-box.psa {
    background: linear-gradient(135deg, rgba(5, 150, 105, 0.4), rgba(4, 120, 87, 0.2));
    border-left: 4px solid var(--psa-border);
  }
  .class-box.virtual {
    background: linear-gradient(135deg, rgba(220, 38, 38, 0.4), rgba(185, 28, 28, 0.2));
    border-left: 4px solid var(--virt-color);
  }
  .class-box.standard {
    background: linear-gradient(135deg, rgba(56, 189, 248, 0.25), rgba(3, 105, 161, 0.15));
    border-left: 4px solid var(--accent);
  }
  .subject-name {
    font-weight: 700;
    font-size: 12px;
    color: #fff;
    margin-bottom: 4px;
    line-height: 1.3;
  }
  .subject-sub {
    font-size: 11px;
    color: #cbd5e1;
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 6px;
    flex-wrap: wrap;
  }
  .room-badge {
    padding: 2px 7px;
    border-radius: 4px;
    font-weight: 700;
    font-size: 11px;
    display: inline-flex;
    align-items: center;
    gap: 3px;
  }
  .room-badge.iceb {
    background: #0284c7;
    color: #fff;
  }
  .room-badge.psa {
    background: #059669;
    color: #fff;
  }
  .room-badge.virtual {
    background: #dc2626;
    color: #fff;
  }
  .badge-demand {
    background: rgba(0, 0, 0, 0.35);
    padding: 2px 6px;
    border-radius: 4px;
    font-weight: 600;
    color: #94a3b8;
  }
  .empty-cell {
    color: #1e293b;
    font-size: 16px;
    text-align: center;
    user-select: none;
  }
</style>
</head>
<body>

<div class="header">
  <div class="header-top">
    <div>
      <h1>
        Grade de Horários Integrada
        <span class="badge-tag">ICEB / UFOP</span>
      </h1>
      <span style="font-size: 13px; color: var(--text-muted);">Alocação de Salas Inteligente via BRKGA (Otimizado contra Deslocamentos)</span>
    </div>

    <!-- Seletor de Modo de Visualização -->
    <div class="tabs">
      <button id="tabCourse" class="tab-btn active" onclick="switchMode('course')">
        🎓 Por Curso & Período
      </button>
      <button id="tabRoom" class="tab-btn" onclick="switchMode('room')">
        🏢 Por Sala Física
      </button>
    </div>
  </div>

  <div class="controls-bar">
    <!-- Controles para Visão por Curso & Período -->
    <div id="courseControls" class="control-group">
      <label for="courseSelect">Curso:</label>
      <select id="courseSelect" onchange="onCourseChange()"></select>

      <label for="periodSelect" style="margin-left: 12px;">Período:</label>
      <select id="periodSelect" onchange="renderSchedule()"></select>
    </div>

    <!-- Controles para Visão por Sala -->
    <div id="roomControls" class="control-group" style="display: none;">
      <label for="roomSelect">Escolha a Sala:</label>
      <select id="roomSelect" onchange="renderSchedule()"></select>
    </div>

    <!-- Legenda Prédios -->
    <div class="legend" id="bldgLegend">
      <div class="legend-item"><span class="dot iceb"></span> ICEB Central</div>
      <div class="legend-item"><span class="dot psa"></span> PSA (Prédio Sala de Aula)</div>
    </div>
  </div>
</div>

<div class="table-container">
  <table>
    <thead>
      <tr>
        <th class="time-col">Horário</th>
        <th>Segunda-feira</th>
        <th>Terça-feira</th>
        <th>Quarta-feira</th>
        <th>Quinta-feira</th>
        <th>Sexta-feira</th>
        <th>Sábado</th>
      </tr>
    </thead>
    <tbody id="gridBody">
    </tbody>
  </table>
</div>

<script>
"""

html_script = f"""const roomData = {json.dumps(room_grid)};
const courseData = {json.dumps(course_grid)};
const coursesList = {json.dumps(courses_available)};
const roomsList = {json.dumps(rooms_sorted)};
const slots = {json.dumps(slots)};
const days = {json.dumps(days)};

let currentMode = 'course'; // 'course' ou 'room'

function initControls() {{
  // Popula cursos
  const courseSel = document.getElementById("courseSelect");
  courseSel.innerHTML = "";
  coursesList.forEach(c => {{
    const opt = document.createElement("option");
    opt.value = c.code;
    opt.textContent = c.name;
    if (c.code === 'COM') opt.selected = true;
    courseSel.appendChild(opt);
  }});
  
  onCourseChange();

  // Popula salas
  const roomSel = document.getElementById("roomSelect");
  roomSel.innerHTML = "";
  roomsList.forEach(r => {{
    const opt = document.createElement("option");
    opt.value = r;
    opt.textContent = r;
    roomSel.appendChild(opt);
  }});
}}

function onCourseChange() {{
  const cCode = document.getElementById("courseSelect").value;
  const courseObj = coursesList.find(c => c.code === cCode);
  const periodSel = document.getElementById("periodSelect");
  periodSel.innerHTML = "";

  if (courseObj && courseObj.periods.length > 0) {{
    courseObj.periods.forEach(p => {{
      const opt = document.createElement("option");
      opt.value = p;
      opt.textContent = (p === 0) ? "Optativas / Geral" : `${{p}}º Período`;
      if (p === 1) opt.selected = true;
      periodSel.appendChild(opt);
    }});
  }} else {{
    const opt = document.createElement("option");
    opt.value = "1";
    opt.textContent = "1º Período";
    periodSel.appendChild(opt);
  }}

  renderSchedule();
}}

function switchMode(mode) {{
  currentMode = mode;
  document.getElementById("tabCourse").classList.toggle("active", mode === 'course');
  document.getElementById("tabRoom").classList.toggle("active", mode === 'room');
  
  document.getElementById("courseControls").style.display = (mode === 'course') ? 'flex' : 'none';
  document.getElementById("roomControls").style.display = (mode === 'room') ? 'flex' : 'none';

  renderSchedule();
}}

function renderSchedule() {{
  const tbody = document.getElementById("gridBody");
  let html = "";

  if (currentMode === 'room') {{
    const room = document.getElementById("roomSelect").value;
    const grid = roomData[room] || {{}};

    for (const [sid, timeStr] of slots) {{
      html += `<tr><td class="time-col">${{timeStr}}</td>`;
      for (const d of days) {{
        const key = `${{sid}}_${{d}}`;
        const items = grid[key] || [];
        if (items.length > 0) {{
          html += `<td>`;
          items.forEach(item => {{
            html += `
              <div class="class-box standard">
                <div class="subject-name">${{item.name}}</div>
                <div class="subject-sub">
                  <span>${{item.code}} • T${{item.turma}}</span>
                  <span class="badge-demand">👥 ${{item.demand}}/${{item.capacity}}</span>
                </div>
              </div>`;
          }});
          html += `</td>`;
        }} else {{
          html += `<td><div class="empty-cell">·</div></td>`;
        }}
      }}
      html += "</tr>";
    }}
  }} else {{
    // Modo Curso & Período
    const cCode = document.getElementById("courseSelect").value;
    const period = document.getElementById("periodSelect").value;
    const grid = (courseData[cCode] && courseData[cCode][period]) ? courseData[cCode][period] : {{}};

    for (const [sid, timeStr] of slots) {{
      html += `<tr><td class="time-col">${{timeStr}}</td>`;
      for (const d of days) {{
        const key = `${{sid}}_${{d}}`;
        const items = grid[key] || [];
        if (items.length > 0) {{
          html += `<td>`;
          items.forEach(item => {{
            const bldgClass = item.building.toLowerCase();
            const bldgIcon = (item.building === 'ICEB') ? '🏛️' : ((item.building === 'PSA') ? '🏢' : '⚠️');
            html += `
              <div class="class-box ${{bldgClass}}">
                <div class="subject-name">${{item.name}}</div>
                <div class="subject-sub">
                  <span>${{item.code}} • T${{item.turma}}</span>
                  <span class="room-badge ${{bldgClass}}">${{bldgIcon}} ${{item.room}}</span>
                </div>
                <div class="subject-sub" style="margin-top: 4px;">
                  <span class="badge-demand">👥 Demanda: ${{item.demand}}</span>
                  <span style="font-size: 10px; color: #94a3b8;">Cap: ${{item.capacity}}</span>
                </div>
              </div>`;
          }});
          html += `</td>`;
        }} else {{
          html += `<td><div class="empty-cell">·</div></td>`;
        }}
      }}
      html += "</tr>";
    }}
  }}

  tbody.innerHTML = html;
}}

initControls();
</script>
</body>
</html>
"""

with open(html_path, 'w', encoding='utf-8') as f:
    f.write(html_header + html_script)

print("Exportado com sucesso: grade_horarios.html com visualização dupla (Curso/Período e Sala)")
