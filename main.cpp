#include <iostream>
#include <vector>
#include <cmath>
#include <thread>
#include <mutex>
#include <queue>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <math.h>

#include "ltr11api.h"
#include "ltr22api.h"

const int LTR11_SLOT = 1;
const int LTR11_TARGET_FREQUENCY = 10000;
const int LTR11_CHANNELS = 2; // Количество каналов для LTR11

const int LTR22_SLOT = 2;
const int LTR22_CHANNELS = 4; // Количество каналов для LTR22

const int BLOCK_SIZE_BASE = 1000;
const int LTR11_BLOCK_CH_SIZE  = BLOCK_SIZE_BASE * LTR11_CHANNELS; // LTR11 Receive Block Channel Size 
const int LTR22_BLOCK_TOTAL_SIZE = BLOCK_SIZE_BASE * LTR22_CHANNELS; // LTR22 Receive Block Total Size 
const DWORD DEFAULT_TIMEOUT = 1000;        // Receive Timeout (ms)

struct DataBlock {
    std::vector<double> samples; // Обработанные данные (в Вольтах)
    int channel_count;           // Количество активных каналов (module.LChQnt)
};

// Thread-safe queues, mutexes for synchronization, and atomic flag for controlling the running state
std::queue<DataBlock> ltr11_queue;
std::queue<DataBlock> ltr22_queue;

std::mutex ltr11_mutex;
std::mutex ltr22_mutex;

std::atomic<bool> is_running(true);

double calculate_channel_rms(const std::vector<double>& full_buffer, int channel_idx, int total_channels) {
    double sum_squares = 0.0;
    int count = 0;

    // Шагаем по буферу с шагом total_channels, начиная с индекса нужного канала
    for (size_t i = channel_idx; i < full_buffer.size(); i += total_channels) {
        sum_squares += full_buffer[i] * full_buffer[i];
        count++;
    }

    if (count == 0) return 0.0;
    return std::sqrt(sum_squares / count);
}

// ПОТОК ОБРАБОТКИ И ВЫВОДА (Красивая вертикальная таблица в два столбика)
void processing_thread_func() {
    // Хранилища для последних значений RMS (размеры под количество ваших каналов)
    std::vector<double> last_ltr11_rms(LTR11_CHANNELS, 0.0); // 2 канала для LTR11
    std::vector<double> last_ltr22_rms(LTR22_CHANNELS, 0.0); // 4 канала для LTR22

    // Отрисовываем пустой каркас таблицы один раз при старте
    std::cout << std::left << std::setw(20) << "LTR11" << " | " << "LTR22\n";
    for (int i = 0; i < LTR22_CHANNELS; ++i) {
        std::cout << std::left << std::setw(20) << " " << " | \n";
    }
    std::cout << std::flush;

    while (is_running || !ltr11_queue.empty() || !ltr22_queue.empty()) {
        bool updated = false;

        // 1. Проверяем новые данные от LTR11
        DataBlock ltr11_block;
        {
            std::lock_guard<std::mutex> lock(ltr11_mutex);
            if (!ltr11_queue.empty()) {
                ltr11_block = std::move(ltr11_queue.front());
                ltr11_queue.pop();
                updated = true;
            }
        }
        if (ltr11_block.channel_count > 0) {
            for (int ch = 0; ch < ltr11_block.channel_count; ++ch) {
                if (ch < last_ltr11_rms.size()) {
                    last_ltr11_rms[ch] = calculate_channel_rms(ltr11_block.samples, ch, ltr11_block.channel_count);
                }
            }
        }

        // 2. Проверяем новые данные от LTR22
        DataBlock ltr22_block;
        {
            std::lock_guard<std::mutex> lock(ltr22_mutex);
            if (!ltr22_queue.empty()) {
                ltr22_block = std::move(ltr22_queue.front());
                ltr22_queue.pop();
                updated = true;
            }
        }
        if (ltr22_block.channel_count > 0) {
            for (int ch = 0; ch < ltr22_block.channel_count; ++ch) {
                if (ch < last_ltr22_rms.size()) {
                    last_ltr22_rms[ch] = calculate_channel_rms(ltr22_block.samples, ch, ltr22_block.channel_count);
                }
            }
        }

        // 3. Перерисовываем таблицу на месте, если пришли обновления
        if (updated) {
            // Поднимаем курсор на 4 строки вверх, чтобы встать на первую строку данных (CH 0)
            std::cout << "\33[4A"; 

            // Построчно выводим данные для каждого канала
            for (int i = 0; i < LTR22_CHANNELS; ++i) {
                std::cout << "\r\33[K"; // Возврат каретки + очистка текущей строки

                // Формируем левую ячейку (LTR11)
                std::string ltr11_str = "";
                if (i < last_ltr11_rms.size()) {
                    std::stringstream ss;
                    ss << "[CH " << i << "]: " << std::fixed << std::setprecision(4) << last_ltr11_rms[i] << " V";
                    ltr11_str = ss.str();
                }
                std::cout << std::left << std::setw(20) << ltr11_str << " | ";

                // Формируем правую ячейку (LTR22)
                if (i < last_ltr22_rms.size()) {
                    std::cout << "[CH " << i << "]: " << std::fixed << std::setprecision(4) << last_ltr22_rms[i] << " V";
                }

                std::cout << "\n"; // Переход на следующую строку таблицы
            }
            std::cout << std::flush;
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    std::cout << "\nProcessing thread stopped." << std::endl;
}


void ltr11_acquisition_loop() {
    TLTR11 module;
    LTR11_Init(&module);

    INT err = LTR11_Open(&module, LTRD_ADDR_DEFAULT, LTRD_PORT_DEFAULT, "", LTR11_SLOT);
    if (err != LTR_OK) {
        std::cerr << "CRITICAL: LTR11_Open error: " << err << std::endl;
        is_running = false;
        return;
    }

    module.StartADCMode = LTR11_STARTADCMODE_INT; // Режим запуска: внутренний
    module.InpMode = LTR11_INPMODE_INT; // Режим синхронизации: внутренний
    module.ADCMode = LTR11_ADCMODE_ACQ; // Режим АЦП: сбор данных
    module.LChQnt = LTR11_CHANNELS;

    // Заполнение таблицы логических каналов
    for (size_t i = 0; i < LTR11_CHANNELS; ++i) {
        int ch_num = i + 1; // Каналы нумеруются с 1
        module.LChTbl[i] = LTR11_CreateLChannel(ch_num, LTR11_CHMODE_COMM, LTR11_CHRANGE_10000MV);
    }

    // Расчет делителей для частоты
    LTR11_FindAdcFreqParams(LTR11_TARGET_FREQUENCY, &module.ADCRate.prescaler, &module.ADCRate.divider, NULL);

    // Применяем настройки
    err = LTR11_SetADC(&module);
    if (err != LTR_OK) {
        std::cerr << "CRITICAL: LTR11_SetADC error: " << err << std::endl;
        LTR11_Close(&module);
        is_running = false;
        return;
    }

    // Выделение буферов 
    INT receivedDataCnt = LTR11_BLOCK_CH_SIZE * module.LChQnt;
    std::vector<DWORD> rbuf(receivedDataCnt, 0);
    std::vector<double> data(receivedDataCnt, 0.0);

    // Запуск сбора данных
    err = LTR11_Start(&module);
    if (err != LTR_OK) {
        std::cerr << "CRITICAL: LTR11_Start error: " << err << std::endl;
        LTR11_Close(&module);
        is_running = false;
        return;
    }

    while (is_running) {
        INT recvd = LTR11_Recv(&module, rbuf.data(), NULL, receivedDataCnt, DEFAULT_TIMEOUT);
        if (recvd == receivedDataCnt) {
            if (LTR11_ProcessData(&module, rbuf.data(), data.data(), &recvd, TRUE, TRUE) == LTR_OK) {
                DataBlock block { data, module.LChQnt };
                std::lock_guard<std::mutex> lock(ltr11_mutex);
                ltr11_queue.push(std::move(block));
            }
        } else if (recvd < 0) break;
    }

    // Остановка АЦП и закрытие модуля при выходе из цикла
    LTR11_Stop(&module);
    LTR11_Close(&module);
    std::cout << "LTR11 acquisition thread stopped." << std::endl;
}

void ltr22_acquisition_loop() {
    TLTR22 module;
    LTR22_Init(&module);

    INT err = LTR22_Open(&module, LTRD_ADDR_DEFAULT, LTRD_PORT_DEFAULT, "", LTR22_SLOT);
    if (err != LTR_OK) {
        std::cerr << "CRITICAL: LTR22_Open error: " << err << std::endl;
        is_running = false;
        return;
    }

    // F_clkin = 20 * 10^6 / freq_dv, F_adc = F_clkin / (128 * (adc384 ? 3 : 2))
    LTR22_SetFreq(&module, false, 3); // 26041 Hz
    for (int i = 0; i < LTR22_CHANNELS; ++i) {
        LTR22_SetADCRange(&module, i, 3);
    }

    LTR22_GetConfig(&module);
    LTR22_GetCalibrCoeffs(&module);

    std::vector<DWORD> rbuf(LTR22_BLOCK_TOTAL_SIZE, 0);
    std::vector<double> data(LTR22_BLOCK_TOTAL_SIZE, 0.0);

    LTR22_StartADC(&module, false);

    while (is_running) {
        int recvd = LTR22_Recv(&module, rbuf.data(), NULL, LTR22_BLOCK_TOTAL_SIZE, DEFAULT_TIMEOUT);
        if (recvd > 0) {
            if (LTR22_ProcessData(&module, rbuf.data(), data.data(), recvd, false, false, NULL) == LTR_OK) {
                DataBlock block;
                block.samples.assign(data.begin(), data.begin() + recvd);
                block.channel_count = LTR22_CHANNELS;

                std::lock_guard<std::mutex> lock(ltr22_mutex);
                ltr22_queue.push(std::move(block));
            }
        } else if (recvd < 0) break;
    }
    LTR22_StopADC(&module);
    LTR22_ClearBuffer(&module, true);
    LTR22_Close(&module);
    std::cout << "LTR22 acquisition thread stopped." << std::endl;
}

void acquisition_thread_test_func() {
    // Этот тестовый поток просто генерирует синусоидальные данные для проверки обработки
    int test_channels = 2;
    int samples_per_block = LTR11_BLOCK_CH_SIZE * test_channels;
    double frequency = 50.0; // 50 Гц
    double sampling_rate = 10000.0; // 10 кГц
    double amplitude = 1.0; // 1 В

    while (is_running) {
        DataBlock block;
        block.channel_count = test_channels;
        block.samples.resize(samples_per_block);

        for (int i = 0; i < samples_per_block; ++i) {
            double t = i / sampling_rate;
            block.samples[i] = amplitude * (rand() / static_cast<double>(RAND_MAX)) * std::sin(2 * 3.14 * frequency * t);
        }

        {
            std::lock_guard<std::mutex> lock(ltr11_mutex);
            ltr11_queue.push(std::move(block));
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Пауза между блоками
    }
    std::cout << "Test acquisition thread stopped." << std::endl;
}

int main() {
    std::cout << "=========================================" << std::endl;
    std::cout << " LTR11 & LTR22 RMS Streaming " << std::endl;
    std::cout << "=========================================" << std::endl;
    std::cout << "Press Enter to stop application...\n" << std::endl;

    // Запуск потоков
    std::thread acq11_thread(ltr11_acquisition_loop);
    std::thread acq22_thread(ltr22_acquisition_loop);
    //std::thread acq11_thread(acquisition_thread_test_func);
    std::thread proc_thread(processing_thread_func);

    // Ждем нажатия Enter для завершения работы
    std::cin.get();

    std::cout << "Stopping application, please wait..." << std::endl;
    is_running = false; // Сигнал для остановки циклов в потоках

    // Дожидаемся корректного завершения потоков
    if (acq11_thread.joinable()) acq11_thread.join();
    if (acq22_thread.joinable()) acq22_thread.join();
    if (proc_thread.joinable()) proc_thread.join();

    std::cout << "Application finished." << std::endl;
    return 0;
}
