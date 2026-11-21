/*
 * save and restore routines
 *
 * @(#)save.c	3.9 (Berkeley) 6/16/81
 */

#include "curses.h"
#include <ctype.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include "rogue.h"

typedef struct stat STAT;

extern char version[], encstr[], *strerror();
/* extern bool _endwin; */
#include <errno.h>

STAT sbuf;

/*
 * ask where to save the game, and save it
 */
save_it()
{
    register FILE *savef;
    register int c;
    char buf[LINELEN];

    /*
     * get file name
     */
    mpos = 0;
    if (file_name[0] != '\0')
    {
	msg("Save file (%s)? ", file_name);
	do
	{
	    c = readchar();
	    if (c == ESCAPE)
	    {
		msg("");
		return(0);
	    }
	} while (c != 'n' && c != 'N' && c != 'y' && c != 'Y');
	mpos = 0;
	if (c == 'y' || c == 'Y')
	{
	    msg("File name: %s", file_name);
	    goto gotfile;
	}
    }

    do
    {
	msg("File name: ");
	mpos = 0;
	buf[0] = '\0';
	if (get_str(buf, cw) == QUIT)
	{
	    msg("");
	    return FALSE;
	}
	if (buf[0] == '~' && strlen(home) + strlen(buf) < LINELEN)
	{
	    strcpy(prbuf, buf[1] == '/' ? buf + 2 : buf + 1);
	    strcpy(buf, home);		/* a file in the home directory */
	    strcat(buf, prbuf);
	}
	strcpy(file_name, buf);
gotfile:
	if (stat(file_name, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
	    unlink(file_name);
	c = open(file_name, O_WRONLY|O_CREAT|O_EXCL, 0400);
	if ((savef = c < 0 ? NULL : fdopen(c, "w")) == NULL)
	    msg(strerror(errno));	/* fake perror() */
    } while (savef == NULL);

    /*
     * write out encrpyted file (after a stat)
     * The fwrite is to force allocation of the buffer before the write
     */
    if (save_file(savef))
	return TRUE;
    c = errno;
    unlink(file_name);
    msg(strerror(c));
    return FALSE;
}

/*
 * end the game at the end of the input, which is where a hangup
 * leads, or on a terminate.  Only an S saves the game.
 */
auto_save(sig)
int sig;
{
    register FILE *savef;
    register int i;

    for (i = 0; i < NSIG; i++)
	signal(i, SIG_IGN);
    if (rg_playing())		/* a file being played back is cut short */
	rg_refuse("Sorry, saved game was not played back.");
#ifdef notdef
    if (sig != 0 || !rg_saveable())	/* only the end of input saves */
#endif
	file_name[0] = '\0';		/* only an S saves the game */
    if (file_name[0] != '\0')
    {
	if (stat(file_name, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
	    unlink(file_name);
	i = open(file_name, O_WRONLY|O_CREAT|O_EXCL, 0400);
	if (i >= 0 && (savef = fdopen(i, "w")) != NULL
	    && !save_file(savef))
	    unlink(file_name);
    }
    exit(1);
}

/*
 * write the saved game on the file
 */
save_file(savef)
register FILE *savef;
{
    register bool ok;

    wmove(cw, LINES-1, 0);
    draw(cw);
#ifdef notdef
    fstat(fileno(savef), &sbuf);
    fwrite("junk", 1, 5, savef);
    fseek(savef, 0L, 0);
    /* _endwin = TRUE; */
    encwrite(version, sbrk(0) - version, savef);
    fclose(savef);
#else
    ok = rg_save(savef);
    return (fclose(savef) == 0 && ok);
#endif
}

restore(file, envp)
register char *file;
char **envp;
{
    register int inf;
    extern char **environ;
    char buf[LINELEN];
    STAT sbuf2;

    if (strcmp(file, "-r") == 0)
	file = file_name;
    if ((inf = open(file, O_RDONLY|O_NONBLOCK)) < 0 || fstat(inf, &sbuf2) < 0)
    {
	perror(file);
	return FALSE;
    }

    fflush(stdout);
    if (encread(buf, strlen(version) + 1, inf) != strlen(version) + 1
	|| strcmp(buf, version) != 0)
    {
	printf("Sorry, saved game is out of date.\n");
	return FALSE;
    }

    fflush(stdout);
    lseek(inf, 0L, 0);
    if (!rg_load(inf, (long) sbuf2.st_size))
	return FALSE;
#ifdef notdef
    brk(version + sbuf2.st_size);
    encread(version, (unsigned int) sbuf2.st_size, inf);
#endif
    /*
     * we do not close the file so that we will have a hold of the
     * inode for as long as possible
     */

#ifdef notdef
    if (!wizard) {
	if (sbuf2.st_ino != sbuf.st_ino || sbuf2.st_dev != sbuf.st_dev) {
	    printf("Sorry, saved game is not in the same file.\n");
	    return FALSE;
	}
	else if (sbuf2.st_ctime - sbuf.st_ctime > 15) {
	    printf("Sorry, file has been touched.\n");
	    return FALSE;
	}
    }
    mpos = 0;
    mvwprintw(cw, 0, 0, "%s: %s", file, ctime(&sbuf2.st_mtime));
#endif

    /*
     * defeat multiple restarting from the same place
     */
    if (!wizard && !rg_checking()) {
	if (sbuf2.st_nlink != 1 || (lstat(file, &sbuf) >= 0 &&
	    (sbuf.st_mode & S_IFMT) == S_IFLNK)) {
	    printf("Cannot restore from a linked file\n");
	    return FALSE;
	}
    }

    environ = envp;
    if (file != file_name && strlen(file) < LINELEN)
	strcpy(file_name, file);
#ifdef notdef
    if (!My_term && isatty(2))
    {
	register char	*sp;

	_tty_ch = 2;
	gettmode();
	if ((sp = getenv("TERM")) == NULL)
	    sp = Def_term;
	setterm(sp);
    }
    else
	setterm(Def_term);
    strcpy(file_name, file);
    setup();
    clearok(curscr, TRUE);
    touchwin(cw);
    srand(getpid());
    playit();
    /*NOTREACHED*/
#endif
    return rg_play(file, inf, sbuf2.st_mtime);
}

/*
 * perform an encrypted write
 */
encwrite(start, size, outf)
register char *start;
unsigned int size;
register FILE *outf;
{
    register char *ep;

    ep = encstr;

    while (size--)
    {
	putc(*start++ ^ *ep++, outf);
	if (*ep == '\0')
	    ep = encstr;
    }
}

/*
 * perform an encrypted read
 */
encread(start, size, inf)
register char *start;
unsigned int size;
register int inf;
{
    register char *ep;
    register int read_size, got = 0;

    for (read_size = 0; read_size < size; read_size += got)
	if ((got = read(inf, start + read_size, size - read_size)) <= 0)
	    break;
    if (got < 0 || read_size == 0)
	return got;

    ep = encstr;

    while (size--)
    {
	*start++ ^= *ep++;
	if (*ep == '\0')
	    ep = encstr;
    }
    return read_size;
}
