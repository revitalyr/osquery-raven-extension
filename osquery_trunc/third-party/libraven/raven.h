#ifndef RAVEN_DLL_H
#define RAVEN_DLL_H

#ifdef __cplusplus
extern "C" {
#endif

#ifdef BUILDING_RAVEN_DLL
#define RAVEN_DLL __declspec(dllexport)
#else
#define RAVEN_DLL __declspec(dllimport)
#endif

// NOTE: this function is not declared extern "C"
int RAVEN_DLL sample(void);

#ifdef __cplusplus
}
#endif

#endif  // RAVEN_DLL_H