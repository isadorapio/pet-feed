import datetime
import os
from pathlib import Path
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
os.environ['TZ'] = 'America/Sao_Paulo'
time.tzset()
results = []

def record(message):
    print(message, flush=True)
    results.append(message)

def run_case(config, commands):
    with tempfile.TemporaryDirectory(prefix='petfeed-test-') as directory:
        folder = Path(directory)
        (folder / 'config.txt').write_text(config)
        proc = subprocess.run([str(ROOT / 'petfeed')], cwd=folder,
                              input=commands, text=True, capture_output=True, timeout=10)
        log_path = folder / 'eventos.log'
        log = log_path.read_text() if log_path.exists() else ''
        return proc, (folder / 'config.txt').read_text(), log

try:
    build = subprocess.run(['make'], cwd=ROOT, text=True, capture_output=True, timeout=30)
    record('COMPILACAO\n' + build.stdout + build.stderr)
    assert build.returncode == 0, 'Falha na compilacao'
    diagnostics = [line for line in build.stderr.splitlines()
                   if not (line.startswith('make:') and
                           ('modification time' in line or 'Clock skew detected' in line))]
    assert not diagnostics, 'Compilacao emitiu diagnosticos: ' + '\n'.join(diagnostics)
    if build.stderr.strip():
        record('OBSERVACAO: make detectou diferenca de relogio entre Windows e WSL; compilacao terminou com sucesso.')

    proc, config, log = run_case('1000 100 50 1 0\n', '1\n99\nabc\n7\n0\n')
    assert proc.returncode == 0 and 'Estoque: 100/1000 g' in proc.stdout
    assert log.count('ENTRADA_INVALIDA') == 2 and '| FIM | 100' in log
    record('PASSOU: estado, entradas invalidas, historico e encerramento normal')

    proc, config, log = run_case('1000 100 80 1 0\n', '5\n30\n5\n900\n6\n0\n')
    expected = ['LIBERACAO_MANUAL | 30', 'RACAO_INSUFICIENTE | 900', 'REABASTECIDO | 1000']
    positions = [log.index(value) for value in expected]
    assert proc.returncode == 0 and positions == sorted(positions)
    assert 'ESTOQUE_BAIXO | 70' in log and config.split()[:2] == ['1000', '1000']
    assert '| FIM | 1000' in log
    record('PASSOU: liberacao manual, estoque insuficiente, alerta, reabastecimento, FIFO e drenagem ao sair')

    hour = (datetime.datetime.now().hour + 2) % 24
    commands = f'2\n{hour}\n10\n30\n2\n{hour}\n10\n30\n3\n1\n{hour}\n11\n40\n1\n4\n1\n0\n'
    proc, config, log = run_case('1000 100 50 1 0\n', commands)
    assert proc.returncode == 0 and log.count('HORARIO_ATUALIZADO') == 3
    assert 'HORARIO_NEGADO' in log and f'{hour:02d}:11 - 40 g' in proc.stdout
    assert config.split() == ['1000', '100', '50', '1', '0']
    record('PASSOU: cadastro, rejeicao de duplicata, alteracao e remocao de horarios')

    proc, config, log = run_case('0 100 50 1 0\n', '0\n')
    assert proc.returncode == 1 and 'CONFIG_INVALIDA' in log
    record('PASSOU: configuracao invalida recusada')

    proc, config, log = run_case('1000 100 50 1 0\n', '')
    assert proc.returncode == 0 and '| FIM | 100' in log
    record('PASSOU: encerramento ao finalizar a entrada')

    with tempfile.TemporaryDirectory(prefix='petfeed-auto-') as directory:
        folder = Path(directory)
        now = datetime.datetime.now()
        (folder / 'config.txt').write_text(f'1000 100 80 1 1\n{now.hour} {now.minute} 30 0\n')
        with tempfile.TemporaryFile(mode='w+') as output:
            proc = subprocess.Popen([str(ROOT / 'petfeed')], cwd=folder,
                                    stdin=subprocess.PIPE, stdout=output, stderr=output, text=True)
            try:
                deadline = time.monotonic() + 5
                while time.monotonic() < deadline:
                    log_path = folder / 'eventos.log'
                    if log_path.exists() and 'LIBERACAO_AUTOMATICA' in log_path.read_text():
                        break
                    time.sleep(0.05)
                proc.communicate('0\n', timeout=5)
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
        log = (folder / 'eventos.log').read_text()
        assert proc.returncode == 0 and log.count('LIBERACAO_AUTOMATICA') == 1
        assert (folder / 'config.txt').read_text().split()[1] == '70'
        assert 'ESTOQUE_BAIXO | 70' in log
        restarted = subprocess.run([str(ROOT / 'petfeed')], cwd=folder, input='1\n0\n',
                                   text=True, capture_output=True, timeout=5)
        assert restarted.returncode == 0 and 'Estoque: 70/1000 g' in restarted.stdout
        assert (folder / 'eventos.log').read_text().count('LIBERACAO_AUTOMATICA') == 1
    record('PASSOU: alimentacao automatica, persistencia e ausencia de repeticao apos reinicio')
    record('RESULTADO: todos os testes passaram. Exemplos originais preservados; testes em pastas temporarias.')
except Exception as error:
    record('FALHOU: ' + repr(error))
    raise
finally:
    (Path(__file__).parent / 'resultado.txt').write_text('\n'.join(results) + '\n', encoding='utf-8')
