% Retro-DOS
% SPDX-License-Identifier: GPL-2.0-or-later
% retrodos.cls: common layout of all manuals, needs LuaLaTeX. See manuals/README.md
%
% \documentclass[german]{retrodos} or [english]
\NeedsTeXFormat{LaTeX2e}
\ProvidesClass{retrodos}[2026/12/31 Retro-DOS manuals]
\newif\ifgerman
\DeclareOption{german}{\germantrue}
\DeclareOption{english}{\germanfalse}
\ProcessOptions\relax
\LoadClass[paper=a4, fontsize=10.5pt, twoside=semi, open=any, DIV=12, BCOR=8mm,
  headings=normal, numbers=noenddot, parskip=half-,
  bibliography=totoc, listof=totoc, headsepline=true]{scrbook}

% ---- Language ----
\ifgerman
  \RequirePackage[ngerman, shorthands=off]{babel}
  \input{lang-de}
\else
  \RequirePackage[english, shorthands=off]{babel}
  \input{lang-en}
\fi

% ---- Fonts and colors ----
\RequirePackage{fontspec}
\defaultfontfeatures{Ligatures=TeX}
\setmainfont{IBMPlexSerif}[Extension=.otf, UprightFont=*-Regular, BoldFont=*-SemiBold,
  ItalicFont=*-Italic, BoldItalicFont=*-SemiBoldItalic]
\setsansfont{IBMPlexSans}[Extension=.otf, UprightFont=*-Regular, BoldFont=*-SemiBold,
  ItalicFont=*-Italic, BoldItalicFont=*-SemiBoldItalic]
\setmonofont{IBMPlexMono}[Extension=.otf, UprightFont=*-Regular, BoldFont=*-SemiBold,
  ItalicFont=*-Italic, BoldItalicFont=*-SemiBoldItalic, Ligatures=TeXReset, Scale=0.92]
\RequirePackage{microtype}
\RequirePackage{xcolor}
\definecolor{dosblue}{HTML}{0000A8}
\definecolor{dosgray}{HTML}{F1F1F4}
\definecolor{dosline}{HTML}{B8B8C8}
\definecolor{dosred}{HTML}{A80000}
\definecolor{dosgreen}{HTML}{00663A}

% ---- Headings, header and footer ----
\KOMAoptions{open=any}
\setkomafont{disposition}{\sffamily\bfseries\color{dosblue}}
\setkomafont{chapter}{\huge}
\setkomafont{part}{\Huge}
\setkomafont{partnumber}{\LARGE}
\RedeclareSectionCommand[beforeskip=0pt, afterskip=1.6\baselineskip]{chapter}
\RedeclareSectionCommand[beforeskip=1.4\baselineskip, afterskip=0.3\baselineskip]{section}
\RedeclareSectionCommand[beforeskip=1\baselineskip, afterskip=0.2\baselineskip]{subsection}
\RedeclareSectionCommand[beforeskip=0.7\baselineskip, afterskip=1pt, font=\small]{subsubsection}
\DeclareTOCStyleEntry[numwidth=3em]{part}{part}
\DeclareTOCStyleEntry[numwidth=2em]{chapter}{chapter}
\DeclareTOCStyleEntry[indent=2em, numwidth=3.3em]{section}{section}
\renewcommand*{\@pnumwidth}{2.2em}
\renewcommand*{\@tocrmarg}{3em}
\RequirePackage[automark, headsepline]{scrlayer-scrpage}
\clearpairofpagestyles
\automark[chapter]{chapter}
\ohead{\pagemark}
\ihead{\headmark}
\cfoot*{}
\ofoot[\pagemark]{}
\setkomafont{pageheadfoot}{\sffamily\footnotesize}
\setkomafont{pagenumber}{\sffamily\footnotesize\bfseries}
\setcounter{tocdepth}{1}
\setcounter{secnumdepth}{1}
\setlength{\emergencystretch}{3em}
\raggedbottom

% ---- Packages ----
\RequirePackage{graphicx, booktabs, longtable, array, enumitem, calc}
\graphicspath{{images/}{../common/}}
\setlist{itemsep=2pt, parsep=2pt, topsep=4pt}
\RequirePackage[most]{tcolorbox}
\RequirePackage{fancyvrb}
\RequirePackage{imakeidx}
\makeindex[intoc, columns=2]
\RequirePackage[hidelinks, unicode, bookmarksnumbered]{hyperref}
\RequirePackage{bookmark}

% ---- What the text uses ----
% \cmd|dir a:\dos|  a command,   \file|a:\autoexec.bat|  a file. A backslash stands for
% itself, but both do not work in headings and in arguments of other commands
\NewDocumentCommand{\cmd}{v}{{\ttfamily\bfseries #1}}
\NewDocumentCommand{\file}{v}{{\ttfamily #1}}
% The same for headings and arguments: write \bs for a backslash
\DeclareRobustCommand{\code}[1]{{\ttfamily #1}}
\newcommand{\bs}{\textbackslash}
% \key{Strg}+\key{C}
\newtcbox{\keybox}{on line, boxsep=0pt, left=2.5pt, right=2.5pt, top=1.5pt, bottom=1.5pt,
  arc=1.5pt, boxrule=0.4pt, colback=dosgray, colframe=dosline, fontupper=\sffamily\footnotesize}
\DeclareRobustCommand{\key}[1]{\keybox{\strut\smash{#1}}}
% Names such as wpa_cli contain an underscore. Formulas do not need it here
\catcode`\_=12
\AtBeginDocument{\catcode`\_=12 }
% \prog{less}: name of a program with a link to its chapter
\DeclareRobustCommand{\prog}[1]{\hyperref[man:#1]{\code{#1}}}
% \menu{Datei}
\DeclareRobustCommand{\menu}[1]{\textsf{#1}}
\newcommand{\RD}{Retro-DOS}

% Screen: \begin{screen} ... \end{screen}. What the user types is ¦i‹dir›
\newcommand{\screeninput}[1]{\textbf{\textcolor{dosblue}{#1}}}
\DefineVerbatimEnvironment{screenverbatim}{Verbatim}
  {commandchars=¦‹›, fontsize=\footnotesize, formatcom=\let\i\screeninput}
\newenvironment{screen}{\VerbatimEnvironment\begin{screenverbatim}}{\end{screenverbatim}}
\tcolorboxenvironment{screen}{enhanced, colback=dosgray, colframe=dosgray, arc=0pt,
  boxrule=0pt, borderline west={2.5pt}{0pt}{dosblue}, left=9pt, right=4pt, top=0pt, bottom=0pt,
  before skip=8pt, after skip=8pt}

% Source code: \snippet{args} prints snippets/args.c, \example{list} one of devel/examples, both
% complete. \begin{ccode} ... \end{ccode} is for a few lines, \begin{plaincode} for anything else
\RequirePackage{listings}
\lstdefinestyle{retrodos}{basicstyle=\ttfamily\fontsize{7.8}{10}\selectfont, columns=fullflexible, keepspaces,
  showstringspaces=false, breaklines, breakindent=2em, upquote, aboveskip=0pt, belowskip=0pt,
  keywordstyle=\bfseries\color{dosblue}, commentstyle=\color{dosgreen}, stringstyle=\color{dosred}}
\lstdefinestyle{c}{style=retrodos, language=C,
  morekeywords={uint8_t,uint16_t,uint32_t,uint64_t,int32_t,int64_t,size_t,FILE}}
\tcbset{codebox/.style={enhanced, breakable, colback=white, colframe=dosline, arc=0pt, boxrule=0.5pt,
  left=6pt, right=4pt, top=3pt, bottom=3pt, before skip=8pt, after skip=8pt, listing only},
  codetitle/.style={title={#1}, fonttitle=\ttfamily\footnotesize\bfseries, coltitle=dosblue,
  colbacktitle=dosgray, toptitle=1pt, bottomtitle=1pt}}
\newtcblisting{ccode}{codebox, listing options={style=c}}
\newtcblisting{plaincode}{codebox, listing options={style=retrodos}}
\newtcbinputlisting{\codefile}[3][1]{codebox, codetitle={#3}, listing file={#2},
  listing options={style=c, firstline=#1}}
% Without the two lines about the license
\newcommand{\snippet}[1]{\codefile[3]{../snippets/#1.c}{#1.c}}
\newcommand{\example}[1]{\codefile{../../../devel/examples/#1.c}{#1.c}\index{#1.c@\code{#1.c}}}
% A whole header, for the appendix
\newcommand{\headerfile}[1]{\lstinputlisting[style=c, basicstyle=\ttfamily\scriptsize, aboveskip=\medskipamount]{#1}}

% \func{key_read}: a function of the C library, also in the index
\DeclareRobustCommand{\func}[1]{\code{#1()}\index{#1@\code{#1()}}}
% \header{screen.h}, likewise
\DeclareRobustCommand{\header}[1]{\code{#1}\index{#1@\code{#1}}}
% \bdos{0x3D}: a function of the BDOS, with a link to its description
\DeclareRobustCommand{\bdos}[1]{\hyperref[bdos:#1]{\code{#1}}}
% \bdosfunction{number}{name}{parameters}{result}{text}{differences}, from bdos2tex.pl
\newcommand{\bdosfunction}[6]{\par\medskip\begin{samepage}\setlength{\parskip}{1pt}\phantomsection\label{bdos:#1}%
  \index{#2@#2 (\code{#1})}\noindent{\sffamily\bfseries\color{dosblue}\code{#1}\enspace #2}\par\nopagebreak
  \noindent{\small\raggedright\code{(#3)}\ifx&#4&\else\ →\ \code{#4}\fi\par}\nopagebreak
  \noindent #5\ifx&#6&\else\ {\small\sffamily\langdifferences}\ #6\fi\par\end{samepage}}

% \begin{note}, {tip} and {warning}
\newcommand{\newhint}[3]{\newtcolorbox{#1}{enhanced, breakable, colback=white, colframe=white,
  arc=0pt, boxrule=0pt, borderline west={2.5pt}{0pt}{#3}, left=9pt, right=0pt, top=2pt,
  bottom=2pt, before skip=9pt, after skip=9pt, before upper={\setlength{\parskip}{4pt}%
  {\sffamily\bfseries\color{#3}#2}\enspace}}}
\newhint{note}{\langnote}{dosblue}
\newhint{tip}{\langtip}{dosgreen}
\newhint{warning}{\langwarning}{dosred}

% \screenshot[width]{file}{caption}, file is in images/. It stays where it is in the text
\newcommand{\screenshot}[3][0.72]{\par\medskip\noindent\begin{minipage}{\linewidth}\centering
  {\setlength{\fboxsep}{0pt}\setlength{\fboxrule}{0.4pt}%
  \fcolorbox{dosline}{black}{\includegraphics[width=#1\linewidth]{#2}}}\par
  \captionof{figure}{#3}\label{fig:#2}\end{minipage}\par\medskip}
\addtokomafont{caption}{\small\sffamily}
\addtokomafont{captionlabel}{\bfseries\color{dosblue}}

% \toolchapter{less}{short description}: chapter about a program
\newcommand{\toolchapter}[2]{\chapter[\texorpdfstring{\code{#1}}{#1}: #2]%
  {\texorpdfstring{\code{#1}}{#1}: #2}\chaptermark{\code{#1}}\label{man:#1}\index{#1@\code{#1}}}

% \reference{less}: options, keys, files and so on from the manual page,
% \fullpage{dir}{\code{dir}}: all of it as a section. man2tex.pl creates the files
\newcommand{\reference}[1]{\section*{\langreference}{\manstyle\input{man/#1-ref}}}
\newcommand{\fullpage}[2]{\section{#2}\label{man:#1}\index{#1@\code{#1}}{\manstyle\input{man/#1-full}}}
\newcommand{\manstyle}{\small\raggedright\setlist[description]{style=nextline, leftmargin=8.6em,
  labelwidth=8.1em, itemsep=0pt, parsep=1pt, topsep=1pt, font=\normalfont}}
\newcommand{\mansection}[1]{\subsubsection*{#1}}
\newcommand{\manexample}[1]{\par{\leftskip=2.2em\noindent\ttfamily #1\par}}
% A manual page can mention a program that has no chapter yet
\newcommand{\manxref}[1]{\@ifundefined{r@man:#1}%
  {\code{#1}\ClassWarning{retrodos}{no chapter for #1}}%
  {\hyperref[man:#1]{\code{#1}} (\langpage~\pageref{man:#1})}}

% ---- Title page and imprint ----
\newcommand{\booktitle}{}
\newcommand{\bookabout}{}
\newcommand{\versionline}{\InputIfFileExists{version}{}{}}
\newcommand{\maketitlepages}{%
  \hypersetup{pdftitle={Retro-DOS: \booktitle}, pdfauthor={Hans-Georg Eßer}}%
  \begin{titlepage}\thispagestyle{empty}\setlength{\parindent}{0pt}
  \begin{tcolorbox}[enhanced, width=\textwidth, colback=dosblue, colframe=white, coltext=white,
    boxrule=1.6pt, sharp corners, left=16mm, right=16mm, top=30mm, bottom=30mm,
    borderline={1.2pt}{-5pt}{dosblue}, fontupper=\ttfamily]
  {\fontsize{40}{46}\selectfont\bfseries RETRO-DOS\par}\vspace{8mm}
  {\fontsize{22}{27}\selectfont \booktitle\par}\vspace{28mm}
  {\Large A:\bs>\rule[-1pt]{0.6em}{2.5pt}\par}
  \end{tcolorbox}
  \vfill{\sffamily\large \bookabout\par}\vspace{6mm}
  {\sffamily Hans-Georg Eßer\hfill \versionline\par}
  \end{titlepage}
  \thispagestyle{empty}\null\vfill{\small\raggedright\langimprint\par}\clearpage}
\endinput
