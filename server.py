import socket, struct, select

clients={}
master=[]
if __name__=='__main__':
    try:
        tcp_sock=socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        tcp_sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR,1)
        tcp_sock.bind(('localhost',7000))
        tcp_sock.listen(10)
    except socket.error as msg:
        print(msg.strerror)
        exit(-1)

    print("Server listening...")
    master.append(tcp_sock)
    while True:
        ready_read,_,_=select.select(master,[],[])
        for fd in ready_read:
            if fd==tcp_sock:
                client_socket,client_addr=tcp_sock.accept()
                data=client_socket.recv(4)
                udp_port=struct.unpack('!i', data)[0]
                #clients[client_socket]=(client_addr[0], udp_port)
                master.append(client_socket)
                print("New client has connected:", client_addr[0], udp_port)

                # send to the new connection the list of all other clients
                client_socket.send(struct.pack('!i', len(list(clients.keys()))))
                for cl in clients.values():
                    string=cl[0]+","+str(cl[1])
                    client_socket.sendall(struct.pack('!i', len(string)))
                    client_socket.sendall(string.encode('ascii'))
                print("Sent the list of clients to", client_socket)

                clients[client_socket] = (client_addr[0], udp_port)
                # send to the other clients that there is a new connection
                for cl in clients.keys():
                    if cl!=client_socket:
                        #print("Sent connection update to", cl)
                        string1 = "Client connected:"
                        #cl.sendall(string1.encode('ascii'))
                        string1+=client_addr[0]+","+str(udp_port)
                        cl.sendall(string1.encode('ascii'))
                print("Sent connection update to the other clients connected")
            # there is data from a client
            else:
                data=fd.recv(1024)
                msg=data.decode('ascii')
                if msg=="QUIT":
                    print("Client", fd, "disconnected")

                    for cl in clients.keys():
                        if cl != fd:
                            #print("Sent disconnection update to", cl)
                            string1="Client disconnected:"
                            #cl.send(string1.encode('ascii'))
                            string1+= clients[fd][0] + "," + str(clients[fd][1])
                            cl.send(string1.encode('ascii'))
                    clients.pop(fd)
                    master.remove(fd)


