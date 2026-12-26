## Objetivo e escopo

Construir um shell interativo de uso geral, seguro e confiável para Linux, mantendo os comandos internos em português e em caixa alta. O brsh é um shell próprio mas deve ter compatibilidade com Bash ou POSIX. A gramática suportada será documentada e ampliada em etapas.

Mantenha e detalhe os comantários usando apenas comentarios de 1 linha \\ e não /**/  e se tiver que fazer comentário de mais de 1 linha salte para a linha de baixo adicione \\ e comente.

O shell precisa reimplementar todos os programas do sistema. Comandos como `ls`, `cp`, `grep`, `find`, `tar`, `git` e compiladores são localizados pelo `PATH` e executados como programas externos. Built-ins são necessários principalmente quando alteram o estado do próprio shell, como `IR-PARA` e `SAIR`.

Reimplementar todos os comandos traduzindo para o português mantendo a estética verbo + preposição como `IR-PARA`, `SALTAR-PARA`.


Como listar tudo o que está disponível na máquina e implementar as mudanças. Implemente todas as flags também em caixa alta maiúscula

• Comandos internos do shell (Bash): compgen -b ou help
• Programas no seu $PATH: echo "$PATH" | tr ':' '\n' | xargs -I{} ls -1 {} 2>/dev/null | sort -u
• Apelidos e funções ativas: alias e declare -F

Principais comandos por categoria

• Navegação e arquivos: ls, cd, pwd, mkdir, rmdir, cp, mv, rm, ln, touch, find, locate, tree
• Leitura, filtro e texto: cat, tac, less, more, head, tail, grep, awk, sed, sort, uniq, wc, diff, cmp, comm, tee
• Permissões, usuários e sessão: sudo, su, chmod, chown, chgrp, umask, useradd, usermod, userdel, groupadd, passwd, whoami, who, id, exit
• Processos e jobs: ps, top, htop, pstree, kill, killall, jobs, bg, fg, nohup, watch, uptime
• Disco, montagem e backup: df, du, free, mount, umount, lsblk, dd, rsync, tar, gzip, gunzip, bzip2, zip, unzip
• Rede e transferência: ip, ifconfig, ping, traceroute, ss, netstat, dig, nslookup, host, whois, ssh, scp, curl, wget, tcpdump, nmap
• Serviços, sistema e pacotes: systemctl, service, journalctl, uname, lsb_release, dmesg, crontab, shutdown, reboot, apt, dpkg, dnf, yum, rpm, pacman
• Shell, variáveis e ajuda: echo, printf, read, export, unset, env, printenv, alias, unalias, history, man, info, apropos, whatis, which, whereis, type, xargs, clear
