#ifndef SEARCH_HISTORY_H
#define SEARCH_HISTORY_H

#include <windows.h>

#define SEARCH_HISTORY_MAX       15
#define SEARCH_HISTORY_QUERY_MAX 512

void SearchHistory_Init(void);
void SearchHistory_SetPath(const wchar_t *filePath);

BOOL SearchHistory_Load(const wchar_t *filePath);
BOOL SearchHistory_Save(const wchar_t *filePath);

BOOL SearchHistory_Add(const wchar_t *query);
BOOL SearchHistory_RemoveAt(int index);
void SearchHistory_Clear(void);

int  SearchHistory_GetCount(void);
const wchar_t* SearchHistory_GetItem(int index);

#endif // SEARCH_HISTORY_H
