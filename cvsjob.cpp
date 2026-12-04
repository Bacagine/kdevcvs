/***************************************************************************
 *   This file was partly taken from cervisia's cvsservice                 *
 *   Copyright 2002-2003 Christian Loose <christian.loose@hamburg.de>      *
 *                                                                         *
 *   Adapted for KDevelop                                                  *
 *   Copyright 2007 Robert Gruber <rgruber@users.sourceforge.net>          *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "cvsjob.h"

#include <QStringList>
#include <KLocalizedString>

#include <interfaces/iplugin.h>
#include <QDir>
#include <QFile>
#include <QProcess>

/**
 * Retorna true se o CVSROOT informado usa o metodo :ext: (acesso via rsh/ssh).
 * Um root sem metodo no formato "[user@]host:/caminho" tambem e tratado
 * pelo cvs como :ext:.
 */
static bool isExtRoot(const QString& root)
{
    const QString r = root.trimmed();
    if (r.startsWith(QLatin1String(":ext:")))
        return true;
    if (r.startsWith(QLatin1Char(':')) || r.startsWith(QLatin1Char('/')))
        return false;
    const int colon = r.indexOf(QLatin1Char(':'));
    return colon > 0 && colon < r.length() - 1;
}

/**
 * Descobre se o job vai acessar um repositorio :ext:.
 * 1. Le o arquivo CVS/Root do diretorio de trabalho (diff, log, annotate...).
 * 2. Senao, procura o argumento "-d <root>" (checkout, import...).
 */
static bool usesExtMethod(const QString& workingDirectory, const QStringList& args)
{
    QFile rootFile(QDir(workingDirectory).absoluteFilePath(QStringLiteral("CVS/Root")));
    if (rootFile.open(QIODevice::ReadOnly)) {
        const QString root = QString::fromLocal8Bit(rootFile.readLine());
        rootFile.close();
        if (!root.trimmed().isEmpty())
            return isExtRoot(root);
    }

    for (int i = 0; i + 1 < args.count(); ++i) {
        if (args.at(i) == QLatin1String("-d") && isExtRoot(args.at(i + 1)))
            return true;
    }

    return false;
}

class CvsJobPrivate
{
public:
    QString     server;
    QString     rsh;
};


CvsJob::CvsJob(const QDir& workingDir, KDevelop::IPlugin* parent, KDevelop::OutputJob::OutputJobVerbosity verbosity)
    : DVcsJob(workingDir, parent, verbosity), d(new CvsJobPrivate)
{
}

CvsJob::CvsJob(KDevelop::IPlugin* parent, KDevelop::OutputJob::OutputJobVerbosity verbosity)
    : DVcsJob(QDir::home(), parent, verbosity), d(new CvsJobPrivate)
{
}

CvsJob::~CvsJob()
{
    delete d;
}

QString CvsJob::cvsCommand()
{
    return dvcsCommand().join(QLatin1Char(' '));
}

void CvsJob::clear()
{
    process()->clearEnvironment();
}

void CvsJob::setDirectory(const QString& directory)
{
    process()->setWorkingDirectory(directory);
}

QString CvsJob::getDirectory()
{
    return directory().absolutePath();
}

void CvsJob::setRSH(const QString& rsh)
{
    d->rsh = rsh;
}

void CvsJob::setServer(const QString& server)
{
    d->server = server;
}

void CvsJob::start()
{
    // O prepareJob() apaga o ambiente do processo (clear()). Para o metodo
    // :ext: o cvs precisa do ambiente herdado (CVS_RSH, SSH_AUTH_SOCK,
    // HOME...), senao o cvs 1.11 usa "rsh" e o comando trava/falha.
    // Para pserver/local o comportamento original e mantido.
    if (usesExtMethod(process()->workingDirectory(), dvcsCommand())) {
        process()->setEnvironment(QProcess::systemEnvironment());

        // Se o KDevelop foi aberto sem CVS_RSH no ambiente (ex.: pelo menu),
        // usa ssh em vez do padrao "rsh" do cvs 1.11.
        if (qgetenv("CVS_RSH").isEmpty()) {
            process()->setEnv(QStringLiteral("CVS_RSH"), QStringLiteral("ssh"));
        }
    }

    if( !d->rsh.isEmpty() ) {
        process()->setEnv(QStringLiteral("CVS_RSH"), d->rsh);
    }

    if( !d->server.isEmpty() ) {
        process()->setEnv(QStringLiteral("CVS_SERVER"), d->server);
    }

    DVcsJob::start();
}
