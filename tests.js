'use strict';

const assert = require('assert');
const { spawn } = require('child_process');
const { createSocket } = require('dgram');
const { join } = require('path');

const createServer = async (numPorts) => {
  const packets = [];
  const sockets = [];
  const ports = [];
  const binds = [];
  for (let i = 0; i < numPorts; ++i) {
    const socket = createSocket('udp4');
    binds.push(new Promise((resolve, reject) => {
      socket.on('error', (err) => reject(err));
      socket.bind(0, '127.0.0.1', () => {
        const { port } = socket.address();
        ports.push(port);
        sockets.push(socket);
        socket.on('message', () => packets.push(port));
        resolve();
      });
    }));
  }
  await Promise.all(binds);
  return {
    ports,
    packets,
    close: () => {
      const promises = [];
      for (const socket of sockets)
        promises.push(new Promise((resolve) => socket.close(resolve)));
      return Promise.all(promises);
    },
  };
};

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

const run = (...args) => new Promise((resolve, reject) => {
  const exePath = join(__dirname, 'portknocker.com');
  args = [ '-i', '127.0.0.1', ...args ].join(' ');
  const proc = spawn(`${exePath} ${args}`, { encoding: 'utf8', shell: true });
  let stdout = '';
  let stderr = '';
  proc.stdout.on('data', (str) => { stdout += str; });
  proc.stderr.on('data', (str) => { stderr += str; });
  proc.on('error', (err) => reject(err));
  proc.on('close', (status, signal) => resolve(
    { status, signal, stdout, stderr }
  ));
});

(async () => {
  {
    const srv = await createServer(3);
    const expected = srv.ports;
    const { status, signal, stdout, stderr } = await run('127.0.0.1', expected);
    assert.strictEqual(
      status,
      0,
      `portknocker exited with status ${status}, signal ${signal};\n`
        + `stderr:\n${stderr}\n\n`
        + `stdout:\n${stdout}\n`
    );
    if (srv.packets.length !== expected.length)
      await sleep(100);
    assert.deepStrictEqual(srv.packets, expected);
    await srv.close();
  }
})();
