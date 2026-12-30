#!/bin/sh
# Start und Stopp des Leseprogramms. IONIQ Tools ruft das beim Hochfahren mit "start" und vor Updates mit "stop" auf.
HIER=${0%/*}

case "${1:-}" in
    start)
        pkill -x zellend 2>/dev/null
        chmod 755 "$HIER/zellend" 2>/dev/null
        if command -v setsid >/dev/null 2>&1; then
            setsid nice -n 10 "$HIER/zellend" </dev/null >/dev/null 2>&1 &
        else
            nice -n 10 "$HIER/zellend" </dev/null >/dev/null 2>&1 &
        fi
        ;;
    stop)
        pkill -x zellend 2>/dev/null
        ;;
    *)
        echo "Aufruf: run.sh start|stop" >&2
        exit 2
        ;;
esac
exit 0
