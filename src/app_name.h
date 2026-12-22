#pragma once
// Nome mostrado ao usuário. No Gurim OS (cmake -DGPUPRO_GURIM=ON) o app se chama Gurim-GPU;
// no Windows e nas demais distribuições continua GPU-PRO.
#ifdef GPUPRO_GURIM
#define APP_NAME "Gurim-GPU"
#else
#define APP_NAME "GPU-PRO"
#endif
#ifdef GPUPRO_GURIM
#define APP_DESKTOP "gurim-gpu"
#else
#define APP_DESKTOP "gpu-pro"
#endif
