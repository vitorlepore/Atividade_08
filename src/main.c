#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <stdio.h>

// Configurações do ADC
#define ADC_NODE DT_NODELABEL(adc0)
#define ADC_RESOLUTION 12
#define ADC_GAIN ADC_GAIN_1
#define ADC_REFERENCE ADC_REF_INTERNAL
#define ADC_ACQUISITION_TIME ADC_ACQ_TIME_DEFAULT
#define ADC_CHANNEL_ID 0

const struct device *adc_dev = DEVICE_DT_GET(ADC_NODE);
static int16_t sample_buffer;

// Estrutura do pacote de dados (Timestamp + Valor do ADC)
struct data_item_t {
    uint32_t timestamp;
    int16_t value;
};

// Cria uma Fila de Mensagens com capacidade para 100 amostras
K_MSGQ_DEFINE(adc_msgq, sizeof(struct data_item_t), 100, 4);


// THREAD 1: AQUISIÇÃO com filtro FIR (Média simples dos últimos 4 valores)

#define FIR_ORDER 4
static int16_t x_history[FIR_ORDER] = {0}; // Buffer para os últimos 4 valores
static int history_index = 0;

void acq_thread(void *arg1, void *arg2, void *arg3) {
    if (!device_is_ready(adc_dev)) return;

    struct adc_channel_cfg channel_cfg = {
        .gain = ADC_GAIN,
        .reference = ADC_REFERENCE,
        .acquisition_time = ADC_ACQUISITION_TIME,
        .channel_id = ADC_CHANNEL_ID,
        .differential = 0,
    };
    adc_channel_setup(adc_dev, &channel_cfg);

    struct adc_sequence sequence = {
        .channels = BIT(ADC_CHANNEL_ID),
        .buffer = &sample_buffer,
        .buffer_size = sizeof(sample_buffer),
        .resolution = ADC_RESOLUTION,
    };

    struct data_item_t data;

    while (1) {
        int err = adc_read(adc_dev, &sequence);
        if (err == 0) {
            // guarda a amostra atual no buffer circular
            x_history[history_index] = sample_buffer;
            history_index = (history_index + 1) % FIR_ORDER;

            // calcula o Filtro FIR 
            int32_t fir_sum = 0;
            for (int i = 0; i < FIR_ORDER; i++) {
                fir_sum += x_history[i];
            }
            int16_t y_n = (int16_t)(fir_sum / FIR_ORDER); // Resultado do filtro 

            // envia o resultado filtrado
            data.timestamp = k_uptime_get_32();
            data.value = y_n; // envia o y_n (filtrado)

            k_msgq_put(&adc_msgq, &data, K_NO_WAIT);
        }
        
        k_usleep(100); 
    }
}

// THREAD 2: COMUNICAÇÃO 

void comm_thread(void *arg1, void *arg2, void *arg3) {
    struct data_item_t data;
    
    while (1) {
        // Fica bloqueada esperando chegar um dado na fila
        k_msgq_get(&adc_msgq, &data, K_FOREVER);
        
        // Imprime os dados
        printk("%u,%d\n", data.timestamp, data.value);
    }
}

// Definição das Threads: Aquisição (Prioridade 5) é maior que Comunicação (Prioridade 7)
K_THREAD_DEFINE(acq_tid, 1024, acq_thread, NULL, NULL, NULL, 5, 0, 0);
K_THREAD_DEFINE(comm_tid, 1024, comm_thread, NULL, NULL, NULL, 7, 0, 0);

int main(void) {
    printk("Iniciando Aquisicao ADC...\n");
    return 0;
}