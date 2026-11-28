/*
 * SSH agent client code.
 *
 * WinSCP (LinSCP): PuTTY 0.85's unix/agent-client.c. Queries take the
 * callback set of the session, in which the reply is selected; the pending
 * queries are guarded by putty_section. There is one agent implementation
 * (SSH_AUTH_SOCK), whichever auth_agent_implementation says.
 */

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h>
#include <pthread.h>

#include "putty.h"
#include "misc.h"
#include "tree234.h"
#include "puttymem.h"

/*
 * WINSCP: the socket of the configuration. It has a mutex of its own, as
 * the configuration is created (and sets it) before PuTTY is initialized
 * (putty_section).
 */
static char *auth_agent_socket = NULL;
static pthread_mutex_t auth_agent_socket_mutex = PTHREAD_MUTEX_INITIALIZER;

void set_auth_agent_socket(const char *path)
{
    char *copy = (path && *path) ? dupstr(path) : NULL;
    char *old;
    pthread_mutex_lock(&auth_agent_socket_mutex);
    old = auth_agent_socket;
    auth_agent_socket = copy;
    pthread_mutex_unlock(&auth_agent_socket_mutex);
    sfree(old);
}

/* WINSCP: the path of the agent socket (to be freed), NULL when there is none */
static char *agent_socket_path(void)
{
    char *result = NULL;
    pthread_mutex_lock(&auth_agent_socket_mutex);
    if (auth_agent_socket)
        result = dupstr(auth_agent_socket);
    pthread_mutex_unlock(&auth_agent_socket_mutex);
    if (!result) {
        const char *p = getenv("SSH_AUTH_SOCK");
        if (p && *p)
            result = dupstr(p);
    }
    return result;
}

bool agent_exists(void)
{
    char *p = agent_socket_path();
    bool result = (p != NULL);
    sfree(p);
    return result;
}

static tree234 *agent_pending_queries;
struct agent_pending_query {
    int fd;
    char *retbuf;
    char sizebuf[4];
    int retsize, retlen;
    void (*callback)(void *, void *, int);
    void *callback_ctx;
};
static int agent_conncmp(void *av, void *bv)
{
    agent_pending_query *a = (agent_pending_query *) av;
    agent_pending_query *b = (agent_pending_query *) bv;
    if (a->fd < b->fd)
        return -1;
    if (a->fd > b->fd)
        return +1;
    return 0;
}
static int agent_connfind(void *av, void *bv)
{
    int afd = *(int *) av;
    agent_pending_query *b = (agent_pending_query *) bv;
    if (afd < b->fd)
        return -1;
    if (afd > b->fd)
        return +1;
    return 0;
}

/*
 * Attempt to read from an agent socket fd. Returns false if the
 * expected response is as yet incomplete; returns true if it's either
 * complete (conn->retbuf non-NULL and filled with something useful)
 * or has failed totally (conn->retbuf is NULL).
 */
static bool agent_try_read(agent_pending_query *conn)
{
    int ret;

    ret = read(conn->fd, conn->retbuf+conn->retlen,
               conn->retsize-conn->retlen);
    if (ret <= 0) {
        if (conn->retbuf != conn->sizebuf) sfree(conn->retbuf);
        conn->retbuf = NULL;
        conn->retlen = 0;
        return true;
    }
    conn->retlen += ret;
    if (conn->retsize == 4 && conn->retlen == 4) {
        conn->retsize = toint(GET_32BIT_MSB_FIRST(conn->retbuf) + 4);
        if (conn->retsize <= 0) {
            conn->retbuf = NULL;
            conn->retlen = 0;
            return true;                 /* way too large */
        }
        assert(conn->retbuf == conn->sizebuf);
        conn->retbuf = snewn(conn->retsize, char);
        memcpy(conn->retbuf, conn->sizebuf, 4);
    }

    if (conn->retlen < conn->retsize)
        return false;                  /* more data to come */

    return true;
}

#ifdef WINSCP
#include <puttyexp.h>

AuthAgentImplementation auth_agent_implementation = AAI_PAGEANT;
#endif

void agent_cancel_query(agent_pending_query *conn)
{
    uxsel_del(conn->fd);
    close(conn->fd);
    WINSCP_PUTTY_SECTION_ENTER;
    del234(agent_pending_queries, conn);
    WINSCP_PUTTY_SECTION_LEAVE;
    if (conn->retbuf && conn->retbuf != conn->sizebuf)
        sfree(conn->retbuf);
    sfree(conn);
}

static void agent_select_result(int fd, int event)
{
    agent_pending_query *conn;

    assert(event == SELECT_R);  /* not selecting for anything but R */

    WINSCP_PUTTY_SECTION_ENTER;
    conn = find234(agent_pending_queries, &fd, agent_connfind);
    WINSCP_PUTTY_SECTION_LEAVE;
    if (!conn) {
        uxsel_del(fd);
        return;
    }

    if (!agent_try_read(conn))
        return;                /* more data to come */

    /*
     * We have now completed the agent query. Do the callback.
     */
    conn->callback(conn->callback_ctx, conn->retbuf, conn->retlen);
    /* Null out conn->retbuf, since ownership of that buffer has
     * passed to the callback. */
    conn->retbuf = NULL;
    agent_cancel_query(conn);
}

Socket *agent_connect(Plug *plug)
{
    char *path = agent_socket_path();
    Socket *s;
    if (!path)
        return new_error_socket_fmt(plug, "SSH_AUTH_SOCK not set");
    s = sk_new(unix_sock_addr(path), 0, false, false, false, false, plug
#ifdef MPEXT
               , 0, 0, NULL
#endif
               );
    sfree(path);
    return s;
}

agent_pending_query *agent_query(
    strbuf *query, void **out, int *outlen,
    void (*callback)(void *, void *, int), void *callback_ctx, struct callback_set * callback_set) // WINSCP
{
    char *name; // WINSCP: allocated
    int sock;
    struct sockaddr_un addr;
    int done;
    agent_pending_query *conn;

    name = agent_socket_path();
    if (!name || strlen(name) >= sizeof(addr.sun_path)) {
        sfree(name);
        goto failure;
    }

    sock = socket(PF_UNIX, SOCK_STREAM, 0);
    if (sock < 0) {
        sfree(name);
        goto failure; // WINSCP: was perror and exit
    }

    cloexec(sock);

    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, name);
    sfree(name);
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(sock);
        goto failure;
    }

    strbuf_finalise_agent_query(query);

    for (done = 0; done < query->len ;) {
        int ret = write(sock, query->s + done,
                        query->len - done);
        if (ret <= 0) {
            close(sock);
            goto failure;
        }
        done += ret;
    }

    conn = snew(agent_pending_query);
    conn->fd = sock;
    conn->retbuf = conn->sizebuf;
    conn->retsize = 4;
    conn->retlen = 0;
    conn->callback = callback;
    conn->callback_ctx = callback_ctx;

    if (!callback) {
        /*
         * Bodge to permit making deliberately synchronous agent
         * requests. Used by Unix Pageant in command-line client mode,
         * which is legit because it really is true that no other part
         * of the program is trying to get anything useful done
         * simultaneously. But this special case shouldn't be used in
         * any more general program.
         */
        no_nonblock(conn->fd);
        while (!agent_try_read(conn))
            /* empty loop body */;

        *out = conn->retbuf;
        *outlen = conn->retlen;
        sfree(conn);
        return NULL;
    }

    /*
     * Otherwise do it properly: add conn to the tree of agent
     * connections currently in flight, return 0 to indicate that the
     * response hasn't been received yet, and call the callback when
     * select_result comes back to us.
     */
    WINSCP_PUTTY_SECTION_ENTER;
    if (!agent_pending_queries)
        agent_pending_queries = newtree234(agent_conncmp);
    add234(agent_pending_queries, conn);
    WINSCP_PUTTY_SECTION_LEAVE;

    uxsel_set(callback_set, sock, SELECT_R, agent_select_result);
    return conn;

  failure:
    *out = NULL;
    *outlen = 0;
    return NULL;
}
