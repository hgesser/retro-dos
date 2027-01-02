/* Retro-DOS
   SPDX-License-Identifier: GPL-3.0-or-later
   procsub.c: <(command) and >(command). There are no named pipes, and a child runs to its
   end before its parent goes on. So the two sides talk through a temporary file:

   <(command)  runs at once and writes the file, then the other command reads it
   >(command)  runs when the other command has written the file and closed it

   The files go as soon as the command that uses them has ended, or when nobody has them
   open any more, as after "exec 3< <(command)", at the latest when the shell ends */
#include "config.h"

#include "bashtypes.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "shell.h"
#include "externs.h"
#include "bdos.h"
#include "execute_cmd.h"
#include "subst.h"

#define HIGH_FD 20	/* for the saved output, far from those that scripts use */

struct procsub
{
  struct procsub *next;
  char *file;
  char *command;	/* still to run, with the file as its input. 0 = only remove the file */
  int out, err;		/* output and errors of this command, or -1 */
  unsigned serial;
  int lingering;	/* its command has ended, but the file was still open */
};

static struct procsub *list, **list_end = &list;
static unsigned next_serial;
static int count, at_exit;

/* Every command asks before it starts, and passes the answer to procsub_finish () */
unsigned
procsub_start (void)
{
  return next_serial;
}

static void
procsub_free (struct procsub *p)
{
  if (p->out >= 0)
    close (p->out);
  if (p->err >= 0)
    close (p->err);
  free (p->file);
  free (p->command);
  free (p);
}

static void
procsub_unlink (struct procsub **link)
{
  struct procsub *p = *link;

  *link = p->next;
  if (p->next == 0)
    list_end = link;
  count--;
  procsub_free (p);
}

/* Run the command of P if the file is closed. 0 = it is not */
static int
procsub_run (struct procsub *p)
{
  char *name, *command;
  int out, err, saved_status;

  name = (char *)xmalloc (strlen (p->file) + 2);
  strcpy (name, p->file);
  strcat (name, "r");
  if (rename (p->file, name) < 0 && errno != ENOENT)	/* refused for an open file */
    {
      free (name);
      return 0;
    }
  free (p->file);
  p->file = savestring (name);

  /* The child forgets the list, see clear_fifo_list (), but needs these */
  command = p->command;
  out = p->out;
  err = p->err;
  p->command = 0;
  p->out = p->err = -1;
  fflush (stdout);
  saved_status = last_command_exit_value;
  process_substitute_run (command, 1, name, out, err);
  last_command_exit_value = saved_status;
  free (name);
  free (command);
  /* This output may be the file of the next one, which has to be closed */
  if (out >= 0)
    close (out);
  if (err >= 0)
    close (err);
  return 1;
}

/* The command that started at SERIAL has ended: run the commands that wait for its output,
   and with REMOVE delete the files, too */
void
procsub_finish (unsigned serial, int remove)
{
  struct procsub *p, **link;
  int again;

  if (list == 0)
    return;
  do
    for (again = 0, p = list; p; p = p->next)
      if (p->command && (p->serial >= serial || (p->lingering && remove)) && procsub_run (p))
	again = 1;
  while (again);

  for (link = &list; remove && (p = *link); )
    if (p->serial < serial && p->lingering == 0)
      link = &p->next;
    else if (p->command == 0 && (unlink (p->file) == 0 || errno == ENOENT))
      procsub_unlink (link);
    else
      {
	p->lingering = 1;
	link = &p->next;
      }
}

/* A child has nothing to do with the files of its parent */
void
clear_fifo_list (void)
{
  while (list)
    procsub_unlink (&list);
}

/* After an error or Ctrl-C: the waiting commands do not run any more */
void
unlink_fifo_list (void)
{
  struct procsub *p, **link;

  for (link = &list; (p = *link); )
    if (unlink (p->file) == 0 || errno == ENOENT)
      procsub_unlink (link);
    else
      {
	p->lingering = 1;
	link = &p->next;
      }
}

/* Close everything that could be one of the files, and give the output back */
static void
procsub_close_all (void)
{
  struct procsub *p;
  int fd, null;

  fflush (stdout);
  fflush (stderr);
  null = open ("/dev/null", O_RDONLY);
  if (null >= 0)
    dup2 (null, 0);
  for (p = list; p; p = p->next)
    if (p->command)
      {
	if (p->out >= 0)
	  dup2 (p->out, 1);
	if (p->err >= 0)
	  dup2 (p->err, 2);
	break;
      }
  for (fd = getdtablesize () - 1; fd > 2; fd--)
    {
      for (p = list; p && p->out != fd && p->err != fd; p = p->next)
	;
      if (p == 0)
	close (fd);
    }
}

void
unlink_all_fifos (void)
{
  if (list == 0)
    return;
  procsub_close_all ();
  unlink_fifo_list ();
}

static void
procsub_exit (void)
{
  at_exit = 0;		/* a child that starts now needs its own */
  if (list == 0)
    return;
  procsub_finish (0, 1);
  if (list == 0)
    return;
  procsub_close_all ();
  procsub_finish (0, 1);
}

/* Children of the shell end at once with Ctrl-C, not with exit () */
static void
procsub_sigint (int sig)
{
  unlink_all_fifos ();
  signal (sig, SIG_DFL);
  raise (sig);
}

/* A new temporary file. With COMMAND this is to read it later */
char *
procsub_file (const char *command)
{
  struct procsub *p;
  struct sigaction action;
  char *name, *s;
  int fd;

  fd = sh_mktmpfd ("sh-np", MT_USERANDOM|MT_USETMPDIR, &name);
  if (fd < 0)
    return (char *)NULL;
  close (fd);
  for (s = name; *s; s++)	/* a://sh-np if the directory is a:/ */
    if (s[0] == '/' && s[1] == '/')
      memmove (s, s + 1, strlen (s));

  p = (struct procsub *)xmalloc (sizeof (struct procsub));
  p->next = 0;
  p->file = savestring (name);
  p->command = command ? savestring (command) : (char *)NULL;
  p->out = command ? fcntl (1, F_DUPFD, HIGH_FD) : -1;
  p->err = command ? fcntl (2, F_DUPFD, HIGH_FD) : -1;
  p->serial = next_serial++;
  p->lingering = 0;
  *list_end = p;
  list_end = &p->next;
  count++;

  if (at_exit == 0)
    at_exit = atexit (procsub_exit) == 0;
  if (sigaction (SIGINT, 0, &action) == 0 && action.sa_handler == SIG_DFL)
    signal (SIGINT, procsub_sigint);
  return name;
}

/* This process is about to become another program. Let a child do that instead, which is the
   one that returns from here, and remove the files when it has ended */
void
procsub_wait (void)
{
  struct sigaction ignore, before;
  int status;
  pid_t pid;

  fflush (stdout);
  memset (&ignore, 0, sizeof ignore);
  ignore.sa_handler = SIG_IGN;
  sigaction (SIGINT, &ignore, &before);	/* so Ctrl-C stays for our parent, see fork () */
  pid = fork ();
  if (pid > 0 && waitpid (pid, &status, 0) == pid)
    {
      if (bdos_call (0x33, BREAK_QUERY))
	{
	  unlink_all_fifos ();
	  _exit (EXIT_BREAK);
	}
      sigaction (SIGINT, &before, 0);
      exit (WEXITSTATUS (status));
    }
  if (before.sa_handler == procsub_sigint)
    before.sa_handler = SIG_DFL;
  sigaction (SIGINT, &before, 0);
  if (pid == 0)
    clear_fifo_list ();
}

int
fifos_pending (void)
{
  return count;
}

int
num_fifos (void)
{
  return count;
}

/* What the rest of Bash calls for named pipes. procsub_finish () does all of it */
void *
copy_fifo_list (int *size)
{
  *size = 0;
  return (void *)NULL;
}

void close_new_fifos (void *, int) { }
void delete_procsubs (void) { }
void set_procsub_status (int, pid_t, int) { }
int find_procsub_child (pid_t) { return -1; }
