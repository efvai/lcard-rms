# LTR11 & LTR22 RMS Streaming

A Windows-based console C++ application for real-time data acquisition and RMS (Root Mean Square) computation from L-Card analog-to-digital conversion modules (LTR11 and LTR22).

## Requirements

### Software
- **CMake** 3.16 or later
- **Visual Studio** 2017 or later (or compatible C++ compiler)
- **C++17** or later support

### Dependencies
- L-Card API libraries (ltr11api, ltr22api) - included in `third_party/` directory

## Compilation

### Build Steps (Windows Command Prompt)

```bash
# Navigate to project directory
cd d:\your\path\lcard-rms

# Create build directory
mkdir build
cd build

# Generate Visual Studio project files
cmake -G "Visual Studio 16 2019" ..

# Build the project
cmake --build . --config Release
```

## Running the Application

### Usage

1. Ensure L-Card RMS devices are connected and powered on
2. Run the application
```bash
# From the build directory
.\Release\lcard_rms.exe
```
3. The program will display a real-time table with RMS voltage readings for each channel:
   ```
   LTR11             | LTR22
   [CH 0]: 0.1234 V  | [CH 0]: 0.5678 V
   [CH 1]: 0.9876 V  | [CH 1]: 0.4321 V
                     | [CH 2]: 0.1111 V
                     | [CH 3]: 0.2222 V
   ```
4. Press **Enter** to gracefully shut down the application

## Configuration

Key parameters in `main.cpp` by default:

| Parameter | Value | Description |
|-----------|-------|-------------|
| `LTR11_SLOT` | 1 | Slot number for LTR11 module |
| `LTR11_TARGET_FREQUENCY` | 10000 Hz | ADC sampling frequency |
| `LTR11_CHANNELS` | 2 | Number of LTR11 channels |
| `LTR22_SLOT` | 2 | Slot number for LTR22 module |
| `LTR22_CHANNELS` | 4 | Number of LTR22 channels |
| `BLOCK_SIZE_BASE` | 1000 | Base block size for data buffers |
| `DEFAULT_TIMEOUT` | 1000 ms | Receive timeout for device communication |

