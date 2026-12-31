// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// expat.h: a small parser for XML with those functions of the library expat that libdom
// calls. NetSurf needs it for pictures in SVG

#pragma once

typedef char XML_Char;
typedef struct XML_ParserStruct *XML_Parser;

enum XML_Status { XML_STATUS_ERROR = 0, XML_STATUS_OK = 1 };
enum XML_ParamEntityParsing { XML_PARAM_ENTITY_PARSING_NEVER };

typedef void (*XML_StartElementHandler)(void *data, const char *name, const char **atts);
typedef void (*XML_EndElementHandler)(void *data, const char *name);
typedef void (*XML_CdataHandler)(void *data);
typedef void (*XML_CharacterDataHandler)(void *data, const char *s, int len);

// Names with a namespace are passed on as namespace, separator, name
XML_Parser XML_ParserCreateNS(const char *encoding, char separator);
void XML_ParserFree(XML_Parser p);
void XML_SetUserData(XML_Parser p, void *data);
void XML_SetElementHandler(XML_Parser p, XML_StartElementHandler start,
                           XML_EndElementHandler end);
void XML_SetCdataSectionHandler(XML_Parser p, XML_CdataHandler start, XML_CdataHandler end);
void XML_SetCharacterDataHandler(XML_Parser p, XML_CharacterDataHandler text);

// Collects the data and parses it with the last call
enum XML_Status XML_Parse(XML_Parser p, const char *s, int len, int last);

// Comments and the DOCTYPE are skipped, nothing is ever fetched from elsewhere
#define XML_SetParamEntityParsing(p, how)          ((void)(p))
#define XML_SetExternalEntityRefHandler(p, f)      ((void)(p), (void)(f))
#define XML_SetCommentHandler(p, f)                ((void)(p), (void)(f))
#define XML_SetStartDoctypeDeclHandler(p, f)       ((void)(p), (void)(f))
#define XML_SetDefaultHandlerExpand(p, f)          ((void)(p), (void)(f))
