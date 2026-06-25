import serial
import matplotlib.pyplot as plt
import matplotlib.animation as animation
from collections import deque
import sys

# CONFIGURAÇÕES DA PORTA SERIAL
PORTA_SERIAL = 'COM3' 
BAUD_RATE = 115200

try:
    ser = serial.Serial(PORTA_SERIAL, BAUD_RATE, timeout=0.1)
    print(f"Conectado à porta {PORTA_SERIAL} com sucesso!")
except Exception as e:
    print(f"Erro ao abrir a porta serial: {e}")
    sys.exit()

# Buffers para armazenar os dados (mantém os últimos 100 pontos visíveis)
MAX_POINTS = 100
tempos = deque(maxlen=MAX_POINTS)
valores = deque(maxlen=MAX_POINTS)

# Configuração da janela do gráfico
fig, ax = plt.subplots(figsize=(10, 5))
linha, = ax.plot([], [], 'b-', lw=2, marker='o', markersize=3)
ax.set_title('Aquisição de Dados ADC em Tempo Real', fontsize=14)
ax.set_xlabel('Tempo (ms)', fontsize=12)
ax.set_ylabel('Valor ADC (Raw)', fontsize=12)
ax.grid(True, linestyle='--', alpha=0.7)

def atualizar_grafico(frame):
    # Lê os dados que estão na fila da porta serial
    while ser.in_waiting > 0:
        try:
            # Lê a linha, remove espaços e quebras de linha
            linha_serial = ser.readline().decode('utf-8').strip()
            
            if linha_serial:
                # Separa o timestamp e o valor pela vírgula
                t_str, v_str = linha_serial.split(',')
                tempos.append(int(t_str))
                valores.append(int(v_str))
        except ValueError:
            pass
        except UnicodeDecodeError:
            pass
            
    # Atualiza o desenho
    if tempos:
        linha.set_data(tempos, valores)
        ax.set_xlim(min(tempos), max(tempos) + 10)
        # Margem no eixo Y
        ax.set_ylim(min(valores) - 100, max(valores) + 100)

        if len(tempos) > 1:
            # Pega o tempo da amostra mais recente e da mais antiga no buffer
            delta_t_ms = tempos[-1] - tempos[0] 
            
            # Evita divisão por zero se as amostras chegarem no mesmo milissegundo
            if delta_t_ms > 0:
                # Frequência = (Número de amostras / Tempo decorrido em segundos)
                freq_hz = (len(tempos) / delta_t_ms) * 1000
                ax.set_title(f'Aquisição ADC | Taxa Atual: {freq_hz:.1f} Hz', fontsize=14)
        # -----------------------------------------
        
    return linha,

# animação que chama a função de atualização a cada 50ms
ani = animation.FuncAnimation(fig, atualizar_grafico, interval=50, cache_frame_data=False)

plt.tight_layout()
plt.show()

# fecha a porta serial quando a janela do gráfico for fechada
ser.close()
print("Conexão encerrada.")