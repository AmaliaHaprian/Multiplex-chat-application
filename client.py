import socket, struct,sys, random,select

clients=[]
client_count=0
master=[]
if __name__=='__main__':
    try:
        tcp_socket=socket.create_connection(('localhost', 7000))
        udp_port=random.randint(5000,6000)

        udp_socket=socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        udp_socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        udp_socket.bind(('127.0.0.1', udp_port))
    except socket.error as msg:
        print(msg.strerror)
        exit(-1)

    # when the client connects it sends to the server its udp port and receives a list of all clients
    tcp_socket.send(struct.pack('!i', udp_port))

    data=tcp_socket.recv(4)
    client_count=struct.unpack('!i',data)[0]
    print("Number of other clients connected:", client_count)
    for i in range(client_count):
        data=tcp_socket.recv(4)
        length=struct.unpack('!i', data)[0]
        info = tcp_socket.recv(length).decode('ascii').split(',')
        print(i, info)
        clients.append((info[0], int(info[-1])))

    master.append(sys.stdin)
    master.append(tcp_socket)
    master.append(udp_socket)

    while True:
        ready_read,_,_=select.select(master,[],[])
        for fd in ready_read:

            # a client has connected/disconnected
            if fd==tcp_socket:
                data=tcp_socket.recv(1024).decode('ascii')
                #print(data)
                list1=data.split(':')
                info=list1[1].split(',')
                if list1[0]=='Client connected':
                    #info=tcp_socket.recv(1024).decode('ascii').split(',')
                    print("New client has connected:", info)
                    clients.append((info[0], int(info[-1])))
                elif list1[0]=='Client disconnected':
                    #info = tcp_socket.recv(1024).decode('ascii').split(',')
                    print("Client disconnected:", info)
                    clients.remove((info[0], int(info[-1])))

            elif fd==sys.stdin:
                msg=sys.stdin.readline().strip()
                if msg=="QUIT":
                    tcp_socket.send(msg.encode('ascii'))
                    tcp_socket.close()
                    udp_socket.close()
                    print("Disconnecting...")
                    exit(0)
                else:
                    for cl in clients:
                        if cl!=udp_socket.getsockname():
                            udp_socket.sendto(msg.encode('ascii'), cl)
            elif fd==udp_socket:
                msg,addr=udp_socket.recvfrom(1024)
                print("Received:",msg.decode('ascii'), "from", addr)
                continue




