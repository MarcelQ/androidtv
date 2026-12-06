#ifndef SB_AGELABEL_H
#define SB_AGELABEL_H
#include "core/app.h"
extern Screen ageLabel;
void agelabel_show(void);   /* Settings > General > Content guard > "What the age labels mean" */
/* development / test (SB_AGELABEL_FIT): the legend's words in every language against its columns and its card. A host
   harness can link just this function (it asks nothing of the drawing world); the app runs it at start and quits */
int agelabel_fit_check(const char *assetDir);
#endif
